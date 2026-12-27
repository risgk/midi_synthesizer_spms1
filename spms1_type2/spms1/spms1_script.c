/*
 * MIDI Synthesizer SPMS-1 (type-2): what the classes of "spms1_script.rb" call, for mruby/c (a trial, see spms1_script.h)
 */
#include "spms1_script_vm.h"

#if defined(SPMS1_SCRIPT)

#include "spms1_script.h"

#include "src/mrubyc/mrubyc.h"

#include "spms1_synth.h"

#define I2C_READ_SIZE_MAX (64)

/* MIDI In */

#define MIDI_QUEUE_SIZE (128)  /* messages, a power of 2 */

volatile int8_t g_spms1_script_midi_open = 0;
static uint32_t s_midi_queue[MIDI_QUEUE_SIZE];
static uint32_t s_midi_in = 0;
static uint32_t s_midi_out = 0;

int spms1_script_midi_has_room(void) { return s_midi_in - s_midi_out < MIDI_QUEUE_SIZE; }

int spms1_script_midi_push(int status, int data_1, int data_2) {
  if (!spms1_script_midi_has_room()) {
    return 0;
  }
  s_midi_queue[s_midi_in++ % MIDI_QUEUE_SIZE] = (uint32_t)status | (uint32_t)data_1 << 8 | (uint32_t)(data_2 & 0xFF) << 16;
  return 1;
}

/* The status and the first data byte are followed all the time, as a script may take the MIDI over, or end, between any two
   bytes. s_sent is the running status that the synth has had of the input itself, or 0. */
void spms1_script_midi_write(uint8_t port, uint8_t byte) {
  static uint8_t s_status[SPMS1_MIDI_PORTS];
  static int16_t s_data_1[SPMS1_MIDI_PORTS] = {-1, -1, -1};
  static uint8_t s_sent[SPMS1_MIDI_PORTS];
  if (byte >= 0x80) {
    if (byte < 0xF8) {
      s_status[port] = (byte < 0xF0) ? byte : 0;
      s_data_1[port] = -1;
      s_sent[port] = 0;
    }
    if (byte >= 0xF0) {
      spms1_midi_write(port, &byte, 1);
    }
    return;
  }
  uint8_t status = s_status[port];
  if (status == 0) {
    spms1_midi_write(port, &byte, 1);  /* in a SysEx */
    return;
  }
  int one = (status & 0xE0) == 0xC0;
  if (!one && s_data_1[port] < 0) {
    s_data_1[port] = byte;
    return;
  }
  uint8_t data_1 = one ? byte : (uint8_t)s_data_1[port];
  s_data_1[port] = -1;
  int to_synth = !g_spms1_script_midi_open ||
                 ((status & 0xF0) == 0xB0 && (data_1 == 6 || (data_1 >= 98 && data_1 <= 101) || data_1 >= 120));
  if (!to_synth) {
    spms1_script_midi_push(status, data_1, one ? -1 : byte);
    return;
  }
  uint8_t message[3];
  uint32_t size = 0;
  if (s_sent[port] != status) {
    message[size++] = status;
    s_sent[port] = status;
  }
  message[size++] = data_1;
  if (!one) {
    message[size++] = byte;
  }
  spms1_midi_write(port, message, size);
}

static void c_midi_open(mrbc_vm *vm, mrbc_value *v, int argc) {
  s_midi_out = s_midi_in;
  g_spms1_script_midi_open = 1;
  SET_NIL_RETURN();
}

/* The status, and the data from bit 8 and bit 16 up (255 for none); -1 while there is no message */
static void c_midi_read(mrbc_vm *vm, mrbc_value *v, int argc) {
  if (s_midi_out == s_midi_in) {
    SET_INT_RETURN(-1);
    return;
  }
  uint32_t message = s_midi_queue[s_midi_out++ % MIDI_QUEUE_SIZE];
  SET_INT_RETURN((int)message);
}

static void c_gpio_init(mrbc_vm *vm, mrbc_value *v, int argc) {
  SET_INT_RETURN(spms1_script_gpio_init(GET_INT_ARG(1), GET_INT_ARG(2)));
}

static void c_gpio_read(mrbc_vm *vm, mrbc_value *v, int argc) {
  SET_INT_RETURN(spms1_script_gpio_read(GET_INT_ARG(1)));
}

static void c_gpio_write(mrbc_vm *vm, mrbc_value *v, int argc) {
  SET_INT_RETURN(spms1_script_gpio_write(GET_INT_ARG(1), GET_INT_ARG(2)));
}

static void c_adc_init(mrbc_vm *vm, mrbc_value *v, int argc) {
  SET_INT_RETURN(spms1_script_adc_init(GET_INT_ARG(1)));
}

static void c_adc_read(mrbc_vm *vm, mrbc_value *v, int argc) {
  SET_INT_RETURN(spms1_script_adc_read(GET_INT_ARG(1)));
}

static void c_pwm_set(mrbc_vm *vm, mrbc_value *v, int argc) {
  SET_INT_RETURN(spms1_script_pwm_set(GET_INT_ARG(1), GET_INT_ARG(2), GET_INT_ARG(3)));
}

static void c_i2c_init(mrbc_vm *vm, mrbc_value *v, int argc) {
  SET_INT_RETURN(spms1_script_i2c_init(GET_INT_ARG(1), GET_INT_ARG(2), GET_INT_ARG(3), GET_INT_ARG(4)));
}

/* unit, address, a String of the bytes, timeout in ms */
static void c_i2c_write(mrbc_vm *vm, mrbc_value *v, int argc) {
  if (argc != 4 || GET_TT_ARG(3) != MRBC_TT_STRING) {
    mrbc_raise(vm, MRBC_CLASS(ArgumentError), "I2C: wrong arguments");
    return;
  }
  SET_INT_RETURN(spms1_script_i2c_write(GET_INT_ARG(1), GET_INT_ARG(2), (const uint8_t *)mrbc_string_cstr(&v[3]),
                                        mrbc_string_size(&v[3]), GET_INT_ARG(4)));
}

/* unit, address, how many bytes, timeout in ms: a String, or nil if it failed */
static void c_i2c_read(mrbc_vm *vm, mrbc_value *v, int argc) {
  uint8_t data[I2C_READ_SIZE_MAX];
  int size = (argc == 4) ? GET_INT_ARG(3) : 0;
  if (size < 1 || size > I2C_READ_SIZE_MAX) {
    mrbc_raise(vm, MRBC_CLASS(ArgumentError), "I2C: 1 to 64 bytes can be read at a time");
    return;
  }
  if (spms1_script_i2c_read(GET_INT_ARG(1), GET_INT_ARG(2), data, size, GET_INT_ARG(4)) != size) {
    SET_NIL_RETURN();
    return;
  }
  mrbc_value result = mrbc_string_new(vm, data, size);
  SET_RETURN(result);
}

void mrbc_spms1_script_init(mrbc_vm *vm) {
  mrbc_class *object = mrbc_class_object;
  mrbc_define_method(vm, object, "_midi_open", c_midi_open);
  mrbc_define_method(vm, object, "_midi_read", c_midi_read);
  mrbc_define_method(vm, object, "_gpio_init", c_gpio_init);
  mrbc_define_method(vm, object, "_gpio_read", c_gpio_read);
  mrbc_define_method(vm, object, "_gpio_write", c_gpio_write);
  mrbc_define_method(vm, object, "_adc_init", c_adc_init);
  mrbc_define_method(vm, object, "_adc_read", c_adc_read);
  mrbc_define_method(vm, object, "_pwm_set", c_pwm_set);
  mrbc_define_method(vm, object, "_i2c_init", c_i2c_init);
  mrbc_define_method(vm, object, "_i2c_write", c_i2c_write);
  mrbc_define_method(vm, object, "_i2c_read", c_i2c_read);
}

#endif  /* SPMS1_SCRIPT */
