/*
 * MIDI Synthesizer SPMS-1 (type-2): class SPMS1 (spms1_synth.rb) for mruby/c, the API of the synth
 * (spms1_synth.h) to Ruby (a trial). All that is of mruby/c is here, so that another VM (mruby, as in
 * PicoRuby) needs only these methods again.
 */
#include "spms1_sequencer.h"

#if SPMS1_TEST_SEQUENCER_VM == SPMS1_TEST_SEQUENCER_VM_MRUBYC

#include "spms1_synth_mrubyc.h"

#include "spms1_synth.h"
#include "src/mrubyc/mrubyc.h"

static int32_t integer_arg(mrbc_value v[], int argc, int i, int32_t otherwise) {
  return (argc >= i && mrbc_type(v[i]) == MRBC_TT_INTEGER) ? (int32_t)mrbc_integer(v[i]) : otherwise;
}

static void c_synth_start(mrbc_vm* vm, mrbc_value v[], int argc) {
  spms1_config_t config = SPMS1_CONFIG_DEFAULT;
  config.i2s_data_pin = (uint8_t)integer_arg(v, argc, 1, config.i2s_data_pin);
  config.i2s_bclk_pin = (uint8_t)integer_arg(v, argc, 2, config.i2s_bclk_pin);
  config.i2s_mute_off_pin = (int8_t)integer_arg(v, argc, 3, config.i2s_mute_off_pin);
  SET_BOOL_RETURN(spms1_start(&config));
}

static uint8_t s_last[3] = {0};  // the last message written that is of 3 bytes

static void c_synth_midi_write(mrbc_vm* vm, mrbc_value v[], int argc) {
  if (argc < 2 || mrbc_type(v[2]) != MRBC_TT_STRING) {
    mrbc_raise(vm, MRBC_CLASS(ArgumentError), 0);
    return;
  }
  const uint8_t* data = (const uint8_t*)mrbc_string_cstr(&v[2]);
  uint32_t size = (uint32_t)mrbc_string_size(&v[2]);
  uint32_t taken = spms1_midi_write((uint8_t)integer_arg(v, argc, 1, SPMS1_MIDI_PORT_SEQUENCER), data, size);
  if (taken == 3) {
    s_last[0] = data[0];
    s_last[1] = data[1];
    s_last[2] = data[2];
  }
  SET_INT_RETURN(taken);
}

static void c_synth_midi_writable(mrbc_vm* vm, mrbc_value v[], int argc) {
  SET_INT_RETURN(spms1_midi_writable((uint8_t)integer_arg(v, argc, 1, SPMS1_MIDI_PORT_SEQUENCER)));
}

void spms1_synth_mrubyc_release(void) {
  if ((s_last[0] & 0xF0) == 0x90) {
    s_last[0] -= 0x10;
    spms1_midi_write(SPMS1_MIDI_PORT_SEQUENCER, s_last, 3);
  }
}

void spms1_synth_mrubyc_init(void) {
  mrbc_class* synth = mrbc_define_class(0, "SPMS1", mrbc_class_object);
  mrbc_define_method(0, synth, "_start", c_synth_start);
  mrbc_define_method(0, synth, "_midi_write", c_synth_midi_write);
  mrbc_define_method(0, synth, "_midi_writable", c_synth_midi_writable);
}

#endif  /* SPMS1_TEST_SEQUENCER_VM == SPMS1_TEST_SEQUENCER_VM_MRUBYC */
