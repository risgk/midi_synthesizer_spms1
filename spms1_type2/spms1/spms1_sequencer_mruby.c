/*
 * MIDI Synthesizer SPMS-1 (type-2): the VM of mruby that runs the sequencer in Ruby
 * (spms1_sequencer.rb) beside the synth (a trial)
 *
 * The script runs in a Fiber: sleep_ms sets the time to wake up at and yields, and
 * spms1_sequencer_run resumes it once that time has come. The times add up from one sleep_ms to the
 * next, not from when each is called, so that the tempo does not drift however late a call is.
 */
#include "spms1_sequencer.h"

#if SPMS1_TEST_SEQUENCER_VM == SPMS1_TEST_SEQUENCER_VM_MRUBY

#include "src/mruby/mruby.h"
#include "spms1_synth_ruby.h"

extern const uint8_t spms1_sequencer_bytecode[];

static mrb_state* s_mrb = 0;
static mrb_value s_fiber;
static uint32_t s_wake_us = 0;
static int s_started = 0;

// How many times a call resumes the script at most, so that one that falls behind gives way
#define SPMS1_SEQUENCER_RUNS_MAX (16)

volatile int32_t g_spms1_sequencer_stopped = 0;

static mrb_value m_sleep_ms(mrb_state* mrb, mrb_value self) {
  mrb_int ms;
  mrb_get_args(mrb, "i", &ms);
  s_wake_us += (uint32_t)((ms > 0) ? ms : 0) * 1000;
  return mrb_fiber_yield(mrb, 0, NULL);  // to be returned at once, with nothing after it
}

static mrb_value load_body(mrb_state* mrb, void* data) {
  (void)data;
  struct RProc* proc = mrb_proc_new(mrb, mrb_read_irep(mrb, spms1_sequencer_bytecode));
  proc->c = NULL;  // the top level, as mrb_load_proc has it
  return mrb_fiber_new(mrb, proc);
}

static mrb_value resume_body(mrb_state* mrb, void* data) {
  (void)data;
  return mrb_fiber_resume(mrb, s_fiber, 0, NULL);
}

void spms1_sequencer_init(void) {
  if (s_mrb) {
    return;
  }
  s_mrb = mrb_open();
  if (!s_mrb) {
    g_spms1_sequencer_stopped = 4;
    return;
  }
  mrb_define_method(s_mrb, s_mrb->kernel_module, "sleep_ms", m_sleep_ms, MRB_ARGS_REQ(1));
  mrb_picoruby_spms1_gem_init(s_mrb);
  mrb_bool error = FALSE;
  s_fiber = mrb_protect_error(s_mrb, load_body, NULL, &error);
  if (error) {
    g_spms1_sequencer_stopped = 4;
    return;
  }
  mrb_gc_register(s_mrb, s_fiber);
}

void spms1_sequencer_run(uint32_t now_us) {
  if (!s_mrb) {
    return;
  }
  if (!s_started) {
    s_started = 1;
    s_wake_us = now_us;
  }
  for (int i = 0; i < SPMS1_SEQUENCER_RUNS_MAX && !g_spms1_sequencer_stopped && (int32_t)(now_us - s_wake_us) >= 0; ++i) {
    int ai = mrb_gc_arena_save(s_mrb);
    mrb_bool error = FALSE;
    mrb_protect_error(s_mrb, resume_body, NULL, &error);
    if (error) {
      g_spms1_sequencer_stopped = 2;
    } else if (!mrb_test(mrb_fiber_alive_p(s_mrb, s_fiber))) {
      g_spms1_sequencer_stopped = 1;
    }
    mrb_gc_arena_restore(s_mrb, ai);
  }
}

void spms1_sequencer_release(void) {
  spms1_synth_ruby_release();
}

#endif  /* SPMS1_TEST_SEQUENCER_VM == SPMS1_TEST_SEQUENCER_VM_MRUBY */
