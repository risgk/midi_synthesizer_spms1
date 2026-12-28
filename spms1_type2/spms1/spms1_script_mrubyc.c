/*
 * MIDI Synthesizer SPMS-1 (type-2): the VM of mruby/c that runs a script, or the phrase in Ruby
 * (spms1_phrase.rb), beside the synth (a trial)
 *
 * One VM. sleep_ms sets the time to wake up at and stops the VM there (flag_preemption);
 * spms1_script_run resumes it once that time has come. The times add up from one sleep_ms to the
 * next, not from when each is called, so that the tempo does not drift however late a call is.
 */
#include "spms1_script_vm.h"

#if SPMS1_SCRIPT_VM == SPMS1_SCRIPT_VM_MRUBYC

#include "src/mrubyc/mrubyc.h"
#define SPMS1_MRUBYC
#include "spms1_synth_ruby.h"
#if defined(SPMS1_SCRIPT)
#include "spms1_script.h"
#include <setjmp.h>
extern const uint8_t spms1_script_bytecode[];
void mrbc_spms1_script_init(mrbc_vm *vm);
static jmp_buf s_aborted;  // to where mruby/c is called from, as it goes on after an abort otherwise
#endif

extern const uint8_t spms1_phrase_bytecode[];

// The VM's memory. Aligned for the doubleword loads and stores mruby/c makes in it.
#define SPMS1_SCRIPT_VM_MEMORY_SIZE (32 * 1024)
static uint8_t s_memory[SPMS1_SCRIPT_VM_MEMORY_SIZE] __attribute__((aligned(8)));
static mrbc_vm* s_vm = 0;
static uint32_t s_wake_us = 0;
static int s_started = 0;

// How many times a call resumes the VM at most, so that a script that falls behind gives way
#define SPMS1_SCRIPT_VM_RUNS_MAX (16)

volatile int32_t g_spms1_script_stopped = 0;

// A script that is later than this, as one that has not slept for a while is, sleeps from now on
#define LATE_US_MAX (100000)

static uint32_t s_now_us = 0;

static void c_sleep_ms(mrbc_vm* vm, mrbc_value v[], int argc) {
  int32_t ms = (argc >= 1 && mrbc_type(v[1]) == MRBC_TT_INTEGER) ? (int32_t)mrbc_integer(v[1]) : 0;
  if ((int32_t)(s_now_us - s_wake_us) > LATE_US_MAX) {
    s_wake_us = s_now_us;
  }
  s_wake_us += (uint32_t)((ms > 0) ? ms : 0) * 1000;
  vm->flag_preemption = 1;  // stop after this call
  SET_NIL_RETURN();
}

void mrbc_hal_abort(const char* s) {
#if defined(SPMS1_SCRIPT)
  if (s) {
    mrbc_printf("%s\n", s);
  }
#endif
  g_spms1_script_stopped = 3;
#if defined(SPMS1_SCRIPT)
  longjmp(s_aborted, 1);
#endif
  for (;;) {
  }
}

void spms1_script_init(void) {
  if (s_vm) {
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
  g_spms1_script_stopped = 0;
  s_started = 0;
  spms1_script_clear_line();
  mrbc_cleanup_vm();
  mrbc_cleanup_symbol();
  if (setjmp(s_aborted)) {
    return;
  }
#else
  const uint8_t* bytecode = spms1_phrase_bytecode;
#endif
  mrbc_init_alloc(s_memory, sizeof(s_memory));
  mrbc_init_global();
  mrbc_init_class();
  mrbc_define_method(0, mrbc_class_object, "sleep_ms", c_sleep_ms);
  mrbc_spms1_type2_init(0);
#if defined(SPMS1_SCRIPT)
  mrbc_spms1_script_init(0);
#endif

  s_vm = mrbc_vm_open(0);
  if (!s_vm || mrbc_load_mrb(s_vm, bytecode) != 0) {
    g_spms1_script_stopped = 4;
    return;
  }
  mrbc_vm_begin(s_vm);
#if defined(SPMS1_SCRIPT)
  spms1_script_port_init(&s_vm->flag_preemption);
  spms1_script_midi_hold();
#endif
}

#if defined(SPMS1_SCRIPT)
// The MIDI goes to the synth by itself again
static void let_go(void) {
  spms1_script_midi_let_go();
  spms1_synth_ruby_release();
}

uint8_t* spms1_script_stop(uint32_t* size) {
  let_go();
  spms1_script_port_reset();
  s_vm = 0;
  g_spms1_script_stopped = 5;
  *size = sizeof(s_memory);
  return s_memory;
}
#endif

void spms1_script_run(uint32_t now_us) {
#if defined(SPMS1_SCRIPT)
  if (spms1_script_loader_run(now_us)) {
    return;
  }
  if (s_vm && !g_spms1_script_stopped && setjmp(s_aborted)) {
    g_spms1_script_in_vm = 0;
    let_go();
    return;
  }
#endif
  if (!s_vm) {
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
    s_vm->flag_preemption = 0;
#if defined(SPMS1_SCRIPT)
    g_spms1_script_in_vm = 1;
#endif
    int ended = mrbc_vm_run(s_vm);
#if defined(SPMS1_SCRIPT)
    g_spms1_script_in_vm = 0;
#endif
    if (mrbc_israised(s_vm)) {
      g_spms1_script_stopped = 2;
#if defined(SPMS1_SCRIPT)
      mrbc_print_vm_exception(s_vm);
#endif
    } else if (ended != 0) {
      g_spms1_script_stopped = 1;
    }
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

void spms1_script_release(void) {
  spms1_synth_ruby_release();
}

#endif  /* SPMS1_SCRIPT_VM == SPMS1_SCRIPT_VM_MRUBYC */
