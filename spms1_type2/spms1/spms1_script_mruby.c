/*
 * MIDI Synthesizer SPMS-1 (type-2): the VM of mruby that runs a script, or the phrase in Ruby
 * (spms1_phrase.rb), beside the synth (a trial)
 *
 * The script is a task of mruby-task, which stops between two instructions once mrb->task.switching is
 * set: sleep_ms sets it, with the time to wake up at, and spms1_script_run goes on with the task once that
 * time has come. The times add up from one sleep_ms to the next, not from when each is called, so that the
 * tempo does not drift however late a call is. Neither the ticks of mruby-task nor its own sleep are used.
 */
#include "spms1_script_vm.h"

#if SPMS1_SCRIPT_VM == SPMS1_SCRIPT_VM_MRUBY

#include <string.h>

#include "src/mruby/mruby.h"
#include "spms1_synth_ruby.h"
#if defined(SPMS1_SCRIPT)
#include "spms1_script.h"
extern const uint8_t spms1_script_bytecode[];
void mrb_spms1_script_init(mrb_state* mrb);
#endif

extern const uint8_t spms1_phrase_bytecode[];

// The VM's memory: all of what mruby allocates is in it, so that a script is stopped by letting it go
#define SPMS1_SCRIPT_VM_MEMORY_SIZE (128 * 1024 / 4 * sizeof(void*))
static uint8_t s_memory[SPMS1_SCRIPT_VM_MEMORY_SIZE] __attribute__((aligned(8)));
static mrb_state* s_mrb = 0;
static mrb_value s_task;
static uint32_t s_wake_us = 0;
static int s_started = 0;

// How many times a call resumes the VM at most, so that a script that falls behind gives way
#define SPMS1_SCRIPT_VM_RUNS_MAX (16)

volatile int32_t g_spms1_script_stopped = 0;

// A script that is later than this, as one that has not slept for a while is, sleeps from now on
#define LATE_US_MAX (100000)

static uint32_t s_now_us = 0;

// The allocator: blocks one after another, each with its size and that of the one before it, and lists of
// those free, by size. A block is joined to the free ones beside it as it is freed.
typedef struct block {
  uint32_t size;  // with this header, a multiple of 8; bit 0: it is used
  uint32_t size_before;  // 0 for the first
  struct block* next;  // of those free only, as is the next
  struct block* previous;
} block_t;
#define BLOCK_HEADER_SIZE (8)
#define BLOCK_SIZE_MIN ((uint32_t)sizeof(block_t))
#define LISTS (32)
static block_t* s_free[LISTS];
static uint32_t s_lists = 0;  // those that are not empty
static uint32_t s_used = 0;
static uint32_t s_used_max = 0;

static block_t* block_after(block_t* block) { return (block_t*)((uint8_t*)block + (block->size & ~7u)); }

// 2 lists for each power of 2
static int list_of(uint32_t size) {
  int top = 31 - __builtin_clz(size);
  int list = (top - 4) * 4 + (int)((size >> (top - 2)) & 3);
  return (list < 0) ? 0 : (list >= LISTS * 2) ? LISTS - 1 : list / 2;
}

static void add_free(block_t* block) {
  int list = list_of(block->size);
  block->previous = 0;
  block->next = s_free[list];
  if (block->next) {
    block->next->previous = block;
  }
  s_free[list] = block;
  s_lists |= 1u << list;
}

static void take_free(block_t* block) {
  int list = list_of(block->size);
  if (block->next) {
    block->next->previous = block->previous;
  }
  if (block->previous) {
    block->previous->next = block->next;
  } else {
    s_free[list] = block->next;
    if (!block->next) {
      s_lists &= ~(1u << list);
    }
  }
}

static void init_memory(void) {
  memset(s_free, 0, sizeof(s_free));
  s_lists = 0;
  s_used = 0;
  s_used_max = 0;
  block_t* block = (block_t*)s_memory;
  block->size = (uint32_t)sizeof(s_memory) - BLOCK_HEADER_SIZE;
  block->size_before = 0;
  block_t* end = block_after(block);  // only its header, and used
  end->size = BLOCK_HEADER_SIZE | 1;
  end->size_before = block->size;
  add_free(block);
}

// Leaves a block, which is not free, with the size, and what is over free
static void cut(block_t* block, uint32_t size) {
  uint32_t over = (block->size & ~7u) - size;
  if (over < BLOCK_SIZE_MIN) {
    return;
  }
  block->size = size | 1;
  block_t* rest = block_after(block);
  rest->size = over;
  rest->size_before = size;
  block_t* after = block_after(rest);
  if (!(after->size & 1)) {
    take_free(after);
    rest->size += after->size;
    after = block_after(rest);
  }
  after->size_before = rest->size;
  add_free(rest);
}

static uint32_t block_size_for(size_t size) {
  uint32_t block_size = ((uint32_t)size + BLOCK_HEADER_SIZE + 7) & ~7u;
  return (block_size < BLOCK_SIZE_MIN) ? BLOCK_SIZE_MIN : block_size;
}

static void* take_memory(size_t size) {
  if (size > sizeof(s_memory)) {
    return NULL;
  }
  uint32_t block_size = block_size_for(size);
  uint32_t lists = s_lists & ~((1u << list_of(block_size)) - 1);
  while (lists) {
    int list = __builtin_ctz(lists);
    for (block_t* block = s_free[list]; block; block = block->next) {
      if (block->size >= block_size) {
        take_free(block);
        block->size |= 1;
        cut(block, block_size);
        s_used += block->size & ~7u;
        s_used_max = (s_used > s_used_max) ? s_used : s_used_max;
        return (uint8_t*)block + BLOCK_HEADER_SIZE;
      }
    }
    lists &= lists - 1;
  }
  return NULL;
}

static void free_memory(void* p) {
  block_t* block = (block_t*)((uint8_t*)p - BLOCK_HEADER_SIZE);
  block->size &= ~7u;
  s_used -= block->size;
  block_t* after = block_after(block);
  if (!(after->size & 1)) {
    take_free(after);
    block->size += after->size;
  }
  if (block->size_before) {
    block_t* before = (block_t*)((uint8_t*)block - block->size_before);
    if (!(before->size & 1)) {
      take_free(before);
      before->size += block->size;
      block = before;
    }
  }
  block_after(block)->size_before = block->size;
  add_free(block);
}

// In place of the one of mruby, which is malloc
void* mrb_basic_alloc_func(void* p, size_t size) {
  if (size == 0) {
    if (p) {
      free_memory(p);
    }
    return NULL;
  }
  if (!p) {
    return take_memory(size);
  }
  if (size > sizeof(s_memory)) {
    return NULL;
  }
  block_t* block = (block_t*)((uint8_t*)p - BLOCK_HEADER_SIZE);
  uint32_t size_was = block->size & ~7u;
  uint32_t block_size = block_size_for(size);
  block_t* after = block_after(block);
  if (block_size > size_was && !(after->size & 1) && size_was + after->size >= block_size) {
    take_free(after);
    block->size += after->size;
    block_after(block)->size_before = block->size & ~7u;
  }
  if (block_size <= (block->size & ~7u)) {
    cut(block, block_size);
    s_used += (block->size & ~7u) - size_was;
    s_used_max = (s_used > s_used_max) ? s_used : s_used_max;
    return p;
  }
  void* moved = take_memory(size);
  if (moved) {
    memcpy(moved, p, size_was - BLOCK_HEADER_SIZE);
    free_memory(p);
  }
  return moved;
}

uint32_t spms1_script_memory_used_max(void) { return s_used_max; }

#if defined(MRB_USE_CUSTOM_RO_DATA_P)
// What is in the flash stays there, and is not copied to the memory: the names, and the bytecode
mrb_bool mrb_ro_data_p(const char* p) { return ((uintptr_t)p >> 28) == 1; }
#endif

// In a block that C calls, where the VM cannot stop, the wait is after it instead
static mrb_value m_sleep_ms(mrb_state* mrb, mrb_value self) {
  (void)self;
  mrb_int ms;
  mrb_get_args(mrb, "i", &ms);
  if ((int32_t)(s_now_us - s_wake_us) > LATE_US_MAX) {
    s_wake_us = s_now_us;
  }
  s_wake_us += (uint32_t)((ms > 0) ? ms : 0) * 1000;
  mrb->task.switching = TRUE;
  return mrb_nil_value();
}

static mrb_value load_body(mrb_state* mrb, void* data) {
  mrb_define_method(mrb, mrb->kernel_module, "sleep_ms", m_sleep_ms, MRB_ARGS_REQ(1));
  mrb_picoruby_spms1_type2_gem_init(mrb);
#if defined(SPMS1_SCRIPT)
  mrb_spms1_script_init(mrb);
#endif
  mrb_irep* irep = mrb_read_irep(mrb, (const uint8_t*)data);
  if (!irep) {
    mrb_raise(mrb, E_SCRIPT_ERROR, "irep load error");
  }
  struct RProc* proc = mrb_proc_new(mrb, irep);
  proc->c = NULL;  // the top level, as mrb_load_proc has it
  s_task = mrb_create_task(mrb, proc, mrb_nil_value(), mrb_nil_value(), mrb_top_self(mrb));
  // One task, as the time to wake up at is one, and no other way to sleep
  mrb_const_remove(mrb, mrb_obj_value(mrb->object_class), mrb_intern_lit(mrb, "Task"));
  mrb_undef_method(mrb, mrb->kernel_module, "usleep");
  return mrb_nil_value();
}

static mrb_value run_body(mrb_state* mrb, void* data) {
  (void)data;
  return mrb_task_run_once(mrb);
}

#if defined(SPMS1_SCRIPT)
// The message, then its class, as mruby/c has them
static mrb_value print_exception_body(mrb_state* mrb, void* data) {
  mrb_value exception = *(mrb_value*)data;
  mrb_value line = mrb_str_dup(mrb, mrb_obj_as_string(mrb, exception));
  mrb_str_cat_lit(mrb, line, " (");
  mrb_str_cat_cstr(mrb, line, mrb_obj_classname(mrb, exception));
  mrb_str_cat_lit(mrb, line, ")\n");
  spms1_script_print(RSTRING_PTR(line), (int)RSTRING_LEN(line));
  return mrb_nil_value();
}

static void let_go(void) {
  spms1_script_midi_let_go();
  spms1_synth_ruby_release();
}
#endif

// mrb_protect_error for a body here; the exception, if any, stops the script
static void stopped_by(mrb_value exception) {
  int no_memory = mrb_obj_is_kind_of(s_mrb, exception, mrb_exc_get_id(s_mrb, mrb_intern_lit(s_mrb, "NoMemoryError")));
  g_spms1_script_stopped = no_memory ? 3 : 2;
#if defined(SPMS1_SCRIPT)
  if (no_memory) {
    spms1_script_print("Not enough memory\n", 18);
  } else {
    mrb_bool error = FALSE;
    mrb_protect_error(s_mrb, print_exception_body, &exception, &error);
  }
#endif
}

static void init(uint32_t unused) {
  (void)unused;
  if (s_mrb) {
    return;
  }
#if defined(SPMS1_SCRIPT)
  const uint8_t* bytecode = spms1_script_kept();
#if defined(SPMS1_RUN_BUILT_IN_SCRIPT)
  if (!bytecode) {
    bytecode = spms1_script_bytecode;
  }
#endif
  if (!bytecode) {
    g_spms1_script_stopped = 5;
    spms1_script_ports_none();
    return;
  }
  if (spms1_script_port_crashed()) {
    g_spms1_script_stopped = 6;
    return;
  }
  spms1_script_clear_line();
#else
  const uint8_t* bytecode = spms1_phrase_bytecode;
#endif
  g_spms1_script_stopped = 0;
  s_started = 0;
  init_memory();
  s_mrb = mrb_open();
  if (!s_mrb) {
    g_spms1_script_stopped = 3;
    return;
  }
  mrb_bool error = FALSE;
  mrb_value result = mrb_protect_error(s_mrb, load_body, (void*)bytecode, &error);
  if (error) {
    stopped_by(result);
    if (g_spms1_script_stopped == 2) {
      g_spms1_script_stopped = 4;
    }
    return;
  }
#if defined(SPMS1_SCRIPT)
  spms1_script_port_init((volatile int8_t*)&s_mrb->task.switching);
  spms1_script_midi_hold();
#endif
}

#if defined(SPMS1_SCRIPT)
uint8_t* spms1_script_stop(uint32_t* size) {
  let_go();
  spms1_script_port_reset();
  s_mrb = 0;
  g_spms1_script_stopped = 5;
  *size = sizeof(s_memory);
  return s_memory;
}
#endif

static void run(uint32_t now_us) {
  if (!s_mrb) {
    return;
  }
  if (!s_started) {
    s_started = 1;
    s_wake_us = now_us;
  }
  s_now_us = now_us;
  if ((int32_t)(now_us - s_wake_us) > (1 << 30)) {  // for one that never sleeps, before the difference wraps around
    s_wake_us = now_us - LATE_US_MAX - 1;
  }
  for (int i = 0; i < SPMS1_SCRIPT_VM_RUNS_MAX && !g_spms1_script_stopped && (int32_t)(now_us - s_wake_us) >= 0; ++i) {
#if defined(SPMS1_SCRIPT)
    g_spms1_script_gave_way = 0;
#endif
    int arena = mrb_gc_arena_save(s_mrb);
    mrb_bool error = FALSE;
#if defined(SPMS1_SCRIPT)
    g_spms1_script_in_vm = 1;
#endif
    mrb_value result = mrb_protect_error(s_mrb, run_body, NULL, &error);
#if defined(SPMS1_SCRIPT)
    g_spms1_script_in_vm = 0;
#endif
    mrb_task* task = (mrb_task*)DATA_PTR(s_task);
    if (error) {
      stopped_by(result);
    } else if (task->status == MRB_TASK_STATUS_DORMANT) {
      if (mrb_obj_is_kind_of(s_mrb, task->result, s_mrb->eException_class)) {
        stopped_by(task->result);
      } else {
        g_spms1_script_stopped = 1;
      }
    }
    mrb_gc_arena_restore(s_mrb, arena);
#if defined(SPMS1_SCRIPT)
    if (g_spms1_script_stopped) {
      let_go();
    }
    if (g_spms1_script_gave_way) {
      return;
    }
#endif
  }
}

#if defined(SPMS1_SCRIPT) && defined(ARDUINO_ARCH_RP2040)
#define CALL(function, value) spms1_script_call_on_vm_stack(function, value)
#else
#define CALL(function, value) function(value)
#endif

void spms1_script_init(void) { CALL(init, 0); }

void spms1_script_run(uint32_t now_us) {
#if defined(SPMS1_SCRIPT)
  if (spms1_script_loader_run(now_us)) {
    return;
  }
#endif
  CALL(run, now_us);
}

void spms1_script_release(void) {
  spms1_synth_ruby_release();
}

#endif  /* SPMS1_SCRIPT_VM == SPMS1_SCRIPT_VM_MRUBY */
