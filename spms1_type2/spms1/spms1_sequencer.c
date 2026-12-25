/*
 * MIDI Synthesizer SPMS-1 (type-2): the VM of mruby/c that runs the sequencer in Ruby
 * (spms1_sequencer.rb) beside the synth (a trial, on the simulators only so far)
 *
 * One VM. sleep_ms sets the time to wake up at and stops the VM there (flag_preemption);
 * spms1_sequencer_run resumes it once that time has come. The times add up from one sleep_ms to the
 * next, not from when each is called, so that the tempo does not drift however late a call is.
 */
#include "spms1_sequencer.h"

#include "src/mrubyc/mrubyc.h"

extern const uint8_t spms1_sequencer_bytecode[];

// The VM's memory. Aligned for the doubleword loads and stores mruby/c makes in it.
#define SPMS1_SEQUENCER_MEMORY_SIZE (32 * 1024)
static uint8_t s_memory[SPMS1_SEQUENCER_MEMORY_SIZE] __attribute__((aligned(8)));
static mrbc_vm* s_vm = 0;
static int (*s_write)(const uint8_t* data, uint32_t size) = 0;
static uint32_t s_wake_us = 0;
static int s_started = 0;

// How many times a call resumes the VM at most, so that a script that falls behind gives way
#define SPMS1_SEQUENCER_RUNS_MAX (16)

volatile int32_t g_spms1_sequencer_stopped = 0;

static void c_sleep_ms(mrbc_vm* vm, mrbc_value v[], int argc) {
  int32_t ms = (argc >= 1 && mrbc_type(v[1]) == MRBC_TT_INTEGER) ? (int32_t)mrbc_integer(v[1]) : 0;
  s_wake_us += (uint32_t)((ms > 0) ? ms : 0) * 1000;
  vm->flag_preemption = 1;  // stop after this call
  SET_NIL_RETURN();
}

// Gives the number of bytes taken, as UART#write: all or none.
static void c_midi_out_write(mrbc_vm* vm, mrbc_value v[], int argc) {
  if (argc < 1 || mrbc_type(v[1]) != MRBC_TT_STRING) {
    mrbc_raise(vm, MRBC_CLASS(ArgumentError), 0);
    return;
  }
  int size = mrbc_string_size(&v[1]);
  SET_INT_RETURN(s_write((const uint8_t*)mrbc_string_cstr(&v[1]), (uint32_t)size) ? size : 0);
}

void mrbc_hal_abort(const char* s) {
  (void)s;
  g_spms1_sequencer_stopped = 3;
  for (;;) {
  }
}

void spms1_sequencer_init(int (*write)(const uint8_t* data, uint32_t size)) {
  if (s_vm) {
    return;
  }
  s_write = write;
  mrbc_init_alloc(s_memory, sizeof(s_memory));
  mrbc_init_global();
  mrbc_init_class();
  mrbc_define_method(0, mrbc_class_object, "sleep_ms", c_sleep_ms);
  mrbc_class* out = mrbc_define_class(0, "SynthMidiOut", mrbc_class_object);
  mrbc_define_method(0, out, "write", c_midi_out_write);

  s_vm = mrbc_vm_open(0);
  if (!s_vm || mrbc_load_mrb(s_vm, spms1_sequencer_bytecode) != 0) {
    g_spms1_sequencer_stopped = 4;
    return;
  }
  mrbc_vm_begin(s_vm);
}

void spms1_sequencer_run(uint32_t now_us) {
  if (!s_vm) {
    return;
  }
  if (!s_started) {
    s_started = 1;
    s_wake_us = now_us;
  }
  for (int i = 0; i < SPMS1_SEQUENCER_RUNS_MAX && !g_spms1_sequencer_stopped && (int32_t)(now_us - s_wake_us) >= 0; ++i) {
    s_vm->flag_preemption = 0;
    int ended = mrbc_vm_run(s_vm);
    if (mrbc_israised(s_vm)) {
      g_spms1_sequencer_stopped = 2;
    } else if (ended != 0) {
      g_spms1_sequencer_stopped = 1;
    }
  }
}
