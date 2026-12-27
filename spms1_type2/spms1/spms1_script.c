/*
 * MIDI Synthesizer SPMS-1 (type-2): what the classes of "spms1_script.rb" call, for mruby/c (a trial, see spms1_script.h)
 */
#include "spms1_script_vm.h"

#if defined(SPMS1_SCRIPT)

#include "spms1_script.h"

#include <string.h>

#include "src/mrubyc/mrubyc.h"

#include "spms1_synth.h"

#define I2C_READ_SIZE_MAX (64)

/* MIDI In */

#define MIDI_QUEUE_SIZE (128)  /* messages, a power of 2 */

volatile int8_t g_spms1_script_midi_open = 0;
static uint32_t s_midi_queue[MIDI_QUEUE_SIZE];
static uint32_t s_midi_in = 0;
static uint32_t s_midi_out = 0;

static int has_room(void) { return s_midi_in - s_midi_out < MIDI_QUEUE_SIZE; }

/* UART MIDI */

typedef struct {
  uint8_t data[SPMS1_SCRIPT_UART_SIZE];
  uint32_t in;
  uint32_t out;
} fifo_t;

volatile int8_t g_spms1_script_uart_open = 0;
static fifo_t s_uart_in;
static fifo_t s_uart_out;
static int s_uart_tx_pin = -1;
static int s_uart_rx_pin = -1;
static int s_uart_speed = 0;
static uint8_t s_uart_last[3] = {0};  /* the last message written that is of 3 bytes */

static uint32_t fifo_size(const fifo_t *fifo) { return fifo->in - fifo->out; }
static void fifo_push(fifo_t *fifo, uint8_t byte) {
  if (fifo_size(fifo) < SPMS1_SCRIPT_UART_SIZE) {
    fifo->data[fifo->in++ % SPMS1_SCRIPT_UART_SIZE] = byte;
  }
}
static uint8_t fifo_pop(fifo_t *fifo) { return fifo->data[fifo->out++ % SPMS1_SCRIPT_UART_SIZE]; }

void spms1_script_uart_midi(int tx_pin, int rx_pin, int speed) {
  s_uart_tx_pin = tx_pin;
  s_uart_rx_pin = rx_pin;
  s_uart_speed = speed;
}

int spms1_script_uart_out(void) { return fifo_size(&s_uart_out) ? fifo_pop(&s_uart_out) : -1; }

void spms1_script_midi_let_go(void) {
  g_spms1_script_midi_open = 0;
  g_spms1_script_uart_open = 0;
  if ((s_uart_last[0] & 0xF0) == 0x90) {
    fifo_push(&s_uart_out, s_uart_last[0] - 0x10);
    fifo_push(&s_uart_out, s_uart_last[1]);
    fifo_push(&s_uart_out, 64);
  }
  s_uart_last[0] = 0;
}

int spms1_script_midi_has_room(uint8_t port) {
  if (port == SPMS1_MIDI_PORT_UART && g_spms1_script_uart_open) {
    return fifo_size(&s_uart_in) < SPMS1_SCRIPT_UART_SIZE;
  }
  return !g_spms1_script_midi_open || has_room();
}

int spms1_script_midi_push(int status, int data_1, int data_2) {
  if (!has_room()) {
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
  int to_uart = port == SPMS1_MIDI_PORT_UART && g_spms1_script_uart_open;
  if (to_uart) {
    fifo_push(&s_uart_in, byte);
  }
  if (byte >= 0x80) {
    if (byte < 0xF8) {
      s_status[port] = (byte < 0xF0) ? byte : 0;
      s_data_1[port] = -1;
      s_sent[port] = 0;
    }
    if (to_uart) {
      return;
    }
    if (byte == 0xF8 || (byte >= 0xFA && byte <= 0xFC)) {  /* Clock, Start, Continue and Stop */
      if (g_spms1_script_midi_open) {
        spms1_script_midi_push(byte, 255, -1);
        return;
      }
    }
    if (byte >= 0xF0) {
      spms1_midi_write(port, &byte, 1);
    }
    return;
  }
  uint8_t status = s_status[port];
  if (status == 0) {
    if (!to_uart) {
      spms1_midi_write(port, &byte, 1);  /* in a SysEx */
    }
    return;
  }
  int one = (status & 0xE0) == 0xC0;
  if (!one && s_data_1[port] < 0) {
    s_data_1[port] = byte;
    return;
  }
  uint8_t data_1 = one ? byte : (uint8_t)s_data_1[port];
  s_data_1[port] = -1;
  if (to_uart) {
    return;
  }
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

/* tx_pin, rx_pin (-1 for the usual one), baud rate: only those of UART MIDI, which the sketch has begun */
static void c_uart_open(mrbc_vm *vm, mrbc_value *v, int argc) {
  int tx_pin = GET_INT_ARG(1);
  int rx_pin = GET_INT_ARG(2);
  if (s_uart_tx_pin < 0 || (tx_pin >= 0 && tx_pin != s_uart_tx_pin) || (rx_pin >= 0 && rx_pin != s_uart_rx_pin) ||
      GET_INT_ARG(3) != s_uart_speed) {
    SET_INT_RETURN(-1);
    return;
  }
  s_uart_in.out = s_uart_in.in;
  g_spms1_script_uart_open = 1;
  SET_INT_RETURN(0);
}

/* A String, or as much of it as there is room for: how many bytes */
static void c_uart_write(mrbc_vm *vm, mrbc_value *v, int argc) {
  if (argc != 1 || GET_TT_ARG(1) != MRBC_TT_STRING) {
    mrbc_raise(vm, MRBC_CLASS(ArgumentError), "a String of bytes is expected");
    return;
  }
  const uint8_t *data = (const uint8_t *)mrbc_string_cstr(&v[1]);
  uint32_t size = (uint32_t)mrbc_string_size(&v[1]);
  uint32_t room = SPMS1_SCRIPT_UART_SIZE - fifo_size(&s_uart_out);
  if (size > room) {
    size = room;
  }
  for (uint32_t i = 0; i < size; ++i) {
    fifo_push(&s_uart_out, data[i]);
  }
  if (size == 3) {
    memcpy(s_uart_last, data, 3);
  }
  SET_INT_RETURN((int)size);
}

/* How many bytes: a String, which is shorter if there are fewer */
static void c_uart_read(mrbc_vm *vm, mrbc_value *v, int argc) {
  static uint8_t s_data[SPMS1_SCRIPT_UART_SIZE];
  int size = 0;
  while (size < GET_INT_ARG(1) && fifo_size(&s_uart_in) > 0) {
    s_data[size++] = fifo_pop(&s_uart_in);
  }
  mrbc_value result = mrbc_string_new(vm, s_data, size);
  SET_RETURN(result);
}

static void c_uart_available(mrbc_vm *vm, mrbc_value *v, int argc) { SET_INT_RETURN((int)fifo_size(&s_uart_in)); }

/* 0: the time since the start in ms, 1: in us, within the second, and 2: the second of that */
static void c_clock(mrbc_vm *vm, mrbc_value *v, int argc) {
  static uint32_t s_second = 0;
  int what = GET_INT_ARG(1);
  if (what == 2) {
    SET_INT_RETURN((int)s_second);
    return;
  }
  uint64_t us = spms1_script_time_us();
  if (what == 0) {
    SET_INT_RETURN((int)(us / 1000 & 0x7FFFFFFF));
    return;
  }
  s_second = (uint32_t)(us / 1000000);
  SET_INT_RETURN((int)(us % 1000000));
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
  mrbc_define_method(vm, object, "_uart_open", c_uart_open);
  mrbc_define_method(vm, object, "_uart_write", c_uart_write);
  mrbc_define_method(vm, object, "_uart_read", c_uart_read);
  mrbc_define_method(vm, object, "_uart_available", c_uart_available);
  mrbc_define_method(vm, object, "_clock", c_clock);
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
