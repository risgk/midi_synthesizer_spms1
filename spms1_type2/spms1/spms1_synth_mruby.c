/*
 * MIDI Synthesizer SPMS-1 (type-2): class SPMS1 (spms1_synth.rb) for mruby, the API of the synth
 * (spms1_synth.h) to Ruby (a trial), as spms1_synth_mrubyc.c is for mruby/c
 */
#include "spms1_sequencer.h"

#if SPMS1_TEST_SEQUENCER_VM == SPMS1_TEST_SEQUENCER_VM_MRUBY

#include "spms1_synth_mruby.h"

#include "spms1_synth.h"

static mrb_value m_synth_start(mrb_state* mrb, mrb_value self) {
  mrb_int data_pin, bclk_pin, mute_off_pin;
  mrb_get_args(mrb, "iii", &data_pin, &bclk_pin, &mute_off_pin);
  spms1_config_t config = SPMS1_CONFIG_DEFAULT;
  config.i2s_data_pin = (uint8_t)data_pin;
  config.i2s_bclk_pin = (uint8_t)bclk_pin;
  config.i2s_mute_off_pin = (int8_t)mute_off_pin;
  return mrb_bool_value(spms1_start(&config));
}

static uint8_t s_last[3] = {0};  // the last message written that is of 3 bytes

static mrb_value m_synth_midi_write(mrb_state* mrb, mrb_value self) {
  mrb_int port, size;
  const char* data;
  mrb_get_args(mrb, "is", &port, &data, &size);
  uint32_t taken = spms1_midi_write((uint8_t)port, (const uint8_t*)data, (uint32_t)size);
  if (taken == 3) {
    s_last[0] = (uint8_t)data[0];
    s_last[1] = (uint8_t)data[1];
    s_last[2] = (uint8_t)data[2];
  }
  return mrb_fixnum_value((mrb_int)taken);
}

static mrb_value m_synth_midi_writable(mrb_state* mrb, mrb_value self) {
  mrb_int port;
  mrb_get_args(mrb, "i", &port);
  return mrb_fixnum_value((mrb_int)spms1_midi_writable((uint8_t)port));
}

void spms1_synth_mruby_release(void) {
  if ((s_last[0] & 0xF0) == 0x90) {
    s_last[0] -= 0x10;
    spms1_midi_write(SPMS1_MIDI_PORT_SEQUENCER, s_last, 3);
  }
}

void spms1_synth_mruby_init(mrb_state* mrb) {
  struct RClass* synth = mrb_define_class(mrb, "SPMS1", mrb->object_class);
  mrb_define_method(mrb, synth, "_start", m_synth_start, MRB_ARGS_REQ(3));
  mrb_define_method(mrb, synth, "_midi_write", m_synth_midi_write, MRB_ARGS_REQ(2));
  mrb_define_method(mrb, synth, "_midi_writable", m_synth_midi_writable, MRB_ARGS_REQ(1));
}

#endif  /* SPMS1_TEST_SEQUENCER_VM == SPMS1_TEST_SEQUENCER_VM_MRUBY */
