/*
 * MIDI Synthesizer SPMS-1 (type-2): class SPMS1 for mruby and mruby/c, the API of the synth (spms1_synth.h) to Ruby (a
 * trial). The class itself is in Ruby, "../picoruby-spms1_type2/mrblib/spms1.rb"; here are the methods it calls.
 *
 * Built for the scripts and the phrase in Ruby (spms1_script_vm.h), or into the gem, whose "src/spms1.c" includes this file with
 * SPMS1_GEM defined: for mruby (and PicoRuby, whose VM it is), or with SPMS1_MRUBYC defined for mruby/c (or in
 * FemtoRuby, whose VM it is).
 */
#if defined(SPMS1_GEM)
#if defined(PICORB_VM_MRUBYC) && !defined(SPMS1_MRUBYC)
#define SPMS1_MRUBYC
#endif
#if defined(SPMS1_MRUBYC)
#include <mrubyc.h>
#else
#include <mruby.h>
#endif
#else
#include "spms1_script_vm.h"
#if SPMS1_SCRIPT_VM == SPMS1_SCRIPT_VM_MRUBYC
#define SPMS1_MRUBYC
#include "src/mrubyc/mrubyc.h"
#elif SPMS1_SCRIPT_VM == SPMS1_SCRIPT_VM_MRUBY
#include "src/mruby/mruby.h"
#endif
#endif

#if defined(SPMS1_GEM) || SPMS1_SCRIPT_VM != SPMS1_SCRIPT_VM_NONE

#include "spms1_synth_ruby.h"

#include "spms1_synth.h"
#if defined(SPMS1_SCRIPT)
#include "spms1_script.h"
#endif

/* pwm_audio: 1, 0, or -1 for the default: I2S, or in a script, the output of the device, on its own pins */
static int start(int data_pin, int bclk_pin, int mute_off_pin, int pwm_l_pin, int pwm_r_pin,
                 int pwm_audio) {
#if defined(SPMS1_SCRIPT)
  return spms1_script_audio(data_pin, bclk_pin, mute_off_pin, pwm_l_pin, pwm_r_pin, pwm_audio);
#else
  const spms1_config_t config = {(uint8_t)data_pin, (uint8_t)bclk_pin, (int8_t)mute_off_pin,
                                 (uint8_t)pwm_l_pin, (uint8_t)pwm_r_pin, 1, (uint8_t)(pwm_audio > 0)};
  return spms1_start(&config);
#endif
}

static uint8_t s_last[3] = {0};  /* the last message written that is of 3 bytes */

static uint32_t write_bytes(const uint8_t *data, uint32_t size) {
  uint32_t taken = spms1_midi_write(SPMS1_MIDI_PORT_SCRIPT, data, size);
  if (taken == 3) {
    s_last[0] = data[0];
    s_last[1] = data[1];
    s_last[2] = data[2];
  }
  return taken;
}

void spms1_synth_ruby_release(void) {
  if ((s_last[0] & 0xF0) == 0x90) {
    s_last[0] -= 0x10;
    spms1_midi_write(SPMS1_MIDI_PORT_SCRIPT, s_last, 3);
  }
}

/* A message of 1 to 3 bytes, whole or not at all */
static int send(int status, int data_1, int data_2) {
  const uint8_t message[3] = {(uint8_t)status, (uint8_t)data_1, (uint8_t)data_2};
  uint32_t size = (data_1 < 0) ? 1 : (data_2 < 0) ? 2 : 3;
  if (spms1_midi_writable(SPMS1_MIDI_PORT_SCRIPT) < size) {
    return 0;
  }
  return write_bytes(message, size) == size;
}

/* min_us, max_us, budget_us, underruns, and the clock in kHz; 0 starts a new measurement */
static int status_value(int index) {
  static spms1_status_t s_status;
  switch (index) {
  case 0:
    spms1_get_status(&s_status);
    return (int)s_status.min_us;
  case 1:
    return (int)s_status.max_us;
  case 2:
    return (int)s_status.budget_us;
  case 3:
    return (int)s_status.underruns;
  case 4:
    return (int)s_status.system_clock_khz;
  default:
    return s_status.raise_class ? 1 : 0;
  }
}

#if !defined(SPMS1_MRUBYC)

static mrb_value mrb_start(mrb_state *mrb, mrb_value self) {
  mrb_int a, b, c, d, e, f;
  mrb_get_args(mrb, "iiiiii", &a, &b, &c, &d, &e, &f);
  return mrb_bool_value(start((int)a, (int)b, (int)c, (int)d, (int)e, (int)f));
}

static mrb_value mrb_send_message(mrb_state *mrb, mrb_value self) {
  mrb_int a, b, c;
  mrb_get_args(mrb, "iii", &a, &b, &c);
  return mrb_bool_value(send((int)a, (int)b, (int)c));
}

static mrb_value mrb_write(mrb_state *mrb, mrb_value self) {
  const char *data;
  mrb_int size;
  mrb_get_args(mrb, "s", &data, &size);
  return mrb_int_value(mrb, (mrb_int)write_bytes((const uint8_t *)data, (uint32_t)size));
}

static mrb_value mrb_writable(mrb_state *mrb, mrb_value self) {
  return mrb_int_value(mrb, (mrb_int)spms1_midi_writable(SPMS1_MIDI_PORT_SCRIPT));
}

static mrb_value mrb_status(mrb_state *mrb, mrb_value self) {
  mrb_int index;
  mrb_get_args(mrb, "i", &index);
  return mrb_int_value(mrb, status_value((int)index));
}

void mrb_picoruby_spms1_type2_gem_init(mrb_state *mrb) {
  struct RClass *spms1 = mrb_define_class(mrb, "SPMS1", mrb->object_class);
  mrb_define_method(mrb, spms1, "_start", mrb_start, MRB_ARGS_REQ(6));
  mrb_define_method(mrb, spms1, "_send", mrb_send_message, MRB_ARGS_REQ(3));
  mrb_define_method(mrb, spms1, "write", mrb_write, MRB_ARGS_REQ(1));
  mrb_define_method(mrb, spms1, "writable", mrb_writable, MRB_ARGS_NONE());
  mrb_define_method(mrb, spms1, "_status", mrb_status, MRB_ARGS_REQ(1));
}

void mrb_picoruby_spms1_type2_gem_final(mrb_state *mrb) {
}

#else  /* mruby/c */

static void c_start(mrbc_vm *vm, mrbc_value *v, int argc) {
  if (start(GET_INT_ARG(1), GET_INT_ARG(2), GET_INT_ARG(3), GET_INT_ARG(4), GET_INT_ARG(5), GET_INT_ARG(6))) {
    SET_TRUE_RETURN();
  } else {
    SET_FALSE_RETURN();
  }
}

static void c_send(mrbc_vm *vm, mrbc_value *v, int argc) {
  if (send(GET_INT_ARG(1), GET_INT_ARG(2), GET_INT_ARG(3))) {
    SET_TRUE_RETURN();
  } else {
    SET_FALSE_RETURN();
  }
}

static void c_write(mrbc_vm *vm, mrbc_value *v, int argc) {
  if (argc != 1 || GET_TT_ARG(1) != MRBC_TT_STRING) {
    mrbc_raise(vm, MRBC_CLASS(ArgumentError), "a String of MIDI bytes is expected");
    return;
  }
  uint32_t size = (uint32_t)mrbc_string_size(&v[1]);
  SET_INT_RETURN(write_bytes((const uint8_t *)mrbc_string_cstr(&v[1]), size));
}

static void c_writable(mrbc_vm *vm, mrbc_value *v, int argc) {
  SET_INT_RETURN(spms1_midi_writable(SPMS1_MIDI_PORT_SCRIPT));
}

static void c_status(mrbc_vm *vm, mrbc_value *v, int argc) {
  int value = status_value(GET_INT_ARG(1));
  SET_INT_RETURN(value);
}

void mrbc_spms1_type2_init(mrbc_vm *vm) {
  mrbc_class *spms1 = mrbc_define_class(vm, "SPMS1", mrbc_class_object);
  mrbc_define_method(vm, spms1, "_start", c_start);
  mrbc_define_method(vm, spms1, "_send", c_send);
  mrbc_define_method(vm, spms1, "write", c_write);
  mrbc_define_method(vm, spms1, "writable", c_writable);
  mrbc_define_method(vm, spms1, "_status", c_status);
}

#endif  /* SPMS1_MRUBYC */

#endif  /* the gem, or a script or the phrase in Ruby */
