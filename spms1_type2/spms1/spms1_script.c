/*
 * MIDI Synthesizer SPMS-1 (type-2): what the classes of "spms1_script.rb" call, for mruby/c and mruby (see
 * spms1_script.h)
 */
#include "spms1_script_vm.h"

#if defined(SPMS1_SCRIPT)

#include "spms1_script.h"

#include <string.h>

#include "spms1_synth.h"

/* A method for either VM: METHOD(name), INT_ARG(1) and so on, and RETURN_INT, which ends it */
#if SPMS1_SCRIPT_VM == SPMS1_SCRIPT_VM_MRUBYC
#include "src/mrubyc/mrubyc.h"

#define METHOD(name) static void name(mrbc_vm *vm, mrbc_value *v, int argc)
#define ARGS() (argc)
#define INT_ARG(i) GET_INT_ARG(i)
#define IS_STRING_ARG(i) (GET_TT_ARG(i) == MRBC_TT_STRING)
#define STRING_ARG(i) ((const uint8_t *)mrbc_string_cstr(&v[i]))
#define STRING_ARG_SIZE(i) ((int)mrbc_string_size(&v[i]))
#define RETURN_INT(value) do { int result = (value); SET_INT_RETURN(result); return; } while (0)
#define RETURN_NIL() do { SET_NIL_RETURN(); return; } while (0)
#define RETURN_STRING(data, size) do { mrbc_value result = mrbc_string_new(vm, data, size); SET_RETURN(result); return; } while (0)
#define RAISE_ARGUMENT_ERROR(message) do { mrbc_raise(vm, MRBC_CLASS(ArgumentError), message); return; } while (0)
#else
#include "src/mruby/mruby.h"

#define METHOD(name) static mrb_value name(mrb_state *mrb, mrb_value self)
#define ARGS() ((int)mrb_get_argc(mrb))
#define INT_ARG(i) ((ARGS() >= (i)) ? (int)mrb_as_int(mrb, mrb_get_argv(mrb)[(i) - 1]) : 0)
#define IS_STRING_ARG(i) mrb_string_p(mrb_get_argv(mrb)[(i) - 1])
#define STRING_ARG(i) ((const uint8_t *)RSTRING_PTR(mrb_get_argv(mrb)[(i) - 1]))
#define STRING_ARG_SIZE(i) ((int)RSTRING_LEN(mrb_get_argv(mrb)[(i) - 1]))
#define RETURN_INT(value) return mrb_int_value(mrb, value)
#define RETURN_NIL() return mrb_nil_value()
#define RETURN_STRING(data, size) return mrb_str_new(mrb, (const char *)(data), size)
#define RAISE_ARGUMENT_ERROR(message) mrb_raise(mrb, E_ARGUMENT_ERROR, message)
#endif

#define I2C_READ_SIZE_MAX (64)

/* MIDI In */

#define MIDI_QUEUE_SIZE (128)  /* messages, a power of 2 */

volatile int8_t g_spms1_script_midi_open = 0;
static volatile int8_t s_midi_held = 0;  /* a script runs, and has not started the MIDI yet */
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
static uint8_t s_uart_last[3] = {0};  /* the last message written that is of 3 bytes */

static uint32_t fifo_size(const fifo_t *fifo) { return fifo->in - fifo->out; }
static void fifo_push(fifo_t *fifo, uint8_t byte) {
  if (fifo_size(fifo) < SPMS1_SCRIPT_UART_SIZE) {
    fifo->data[fifo->in++ % SPMS1_SCRIPT_UART_SIZE] = byte;
  }
}
static uint8_t fifo_pop(fifo_t *fifo) { return fifo->data[fifo->out++ % SPMS1_SCRIPT_UART_SIZE]; }

void spms1_script_midi_hold(void) { s_midi_held = 1; }

int spms1_script_uart_out(void) { return fifo_size(&s_uart_out) ? fifo_pop(&s_uart_out) : -1; }

void spms1_script_midi_let_go(void) {
  s_midi_held = 0;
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
  if (s_midi_held && (status & 0xF0) == 0x90 && byte > 0) {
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

/* tx_pin and rx_pin of UART MIDI (-1 for the usual one): -1 if they cannot be used */
METHOD(c_midi_open) {
  if (spms1_script_uart_begin(INT_ARG(1), INT_ARG(2), 0) < 0) {
    RETURN_INT(-1);
  }
  s_midi_out = s_midi_in;
  g_spms1_script_midi_open = 1;
  s_midi_held = 0;
  RETURN_INT(0);
}

/* The status, and the data from bit 8 and bit 16 up (255 for none); -1 while there is no message */
METHOD(c_midi_read) {
  if (s_midi_out == s_midi_in) {
    RETURN_INT(-1);
  }
  uint32_t message = s_midi_queue[s_midi_out++ % MIDI_QUEUE_SIZE];
  RETURN_INT((int)message);
}

/* tx_pin, rx_pin (-1 for the usual one), baud rate */
METHOD(c_uart_open) {
  int speed = INT_ARG(3);
  if (speed < SPMS1_SCRIPT_UART_SPEED_MIN || speed > SPMS1_SCRIPT_UART_SPEED_MAX || spms1_script_uart_begin(INT_ARG(1), INT_ARG(2), speed) != 0) {
    RETURN_INT(-1);
  }
  s_uart_in.out = s_uart_in.in;
  g_spms1_script_uart_open = 1;
  s_midi_held = 0;
  RETURN_INT(0);
}

/* A String, or as much of it as there is room for: how many bytes */
METHOD(c_uart_write) {
  if (ARGS() != 1 || !IS_STRING_ARG(1)) {
    RAISE_ARGUMENT_ERROR("a String of bytes is expected");
  }
  const uint8_t *data = STRING_ARG(1);
  uint32_t size = (uint32_t)STRING_ARG_SIZE(1);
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
  RETURN_INT((int)size);
}

/* How many bytes: a String, which is shorter if there are fewer */
METHOD(c_uart_read) {
  static uint8_t s_data[SPMS1_SCRIPT_UART_SIZE];
  int size = 0;
  while (size < INT_ARG(1) && fifo_size(&s_uart_in) > 0) {
    s_data[size++] = fifo_pop(&s_uart_in);
  }
  RETURN_STRING(s_data, size);
}

METHOD(c_uart_available) { RETURN_INT((int)fifo_size(&s_uart_in)); }

/* 0: the time since the start in ms, 1: in us, within the second, and 2: the second of that */
METHOD(c_clock) {
  static uint32_t s_second = 0;
  int what = INT_ARG(1);
  if (what == 2) {
    RETURN_INT((int)s_second);
  }
  uint64_t us = spms1_script_time_us();
  if (what == 0) {
    RETURN_INT((int)(us / 1000 & 0x7FFFFFFF));
  }
  s_second = (uint32_t)(us / 1000000);
  RETURN_INT((int)(us % 1000000));
}

METHOD(c_gpio_init) {
  RETURN_INT(spms1_script_gpio_init(INT_ARG(1), INT_ARG(2)));
}

METHOD(c_gpio_read) {
  RETURN_INT(spms1_script_gpio_read(INT_ARG(1)));
}

METHOD(c_gpio_write) {
  RETURN_INT(spms1_script_gpio_write(INT_ARG(1), INT_ARG(2)));
}

METHOD(c_adc_init) {
  RETURN_INT(spms1_script_adc_init(INT_ARG(1)));
}

METHOD(c_adc_read) {
  RETURN_INT(spms1_script_adc_read(INT_ARG(1)));
}

METHOD(c_pwm_set) {
  RETURN_INT(spms1_script_pwm_set(INT_ARG(1), INT_ARG(2), INT_ARG(3)));
}

METHOD(c_i2c_init) {
  RETURN_INT(spms1_script_i2c_init(INT_ARG(1), INT_ARG(2), INT_ARG(3), INT_ARG(4)));
}

/* unit, address, a String of the bytes, timeout in ms, and 1 for no STOP after them (not there in the scripts of version 1) */
METHOD(c_i2c_write) {
  if (ARGS() < 4 || ARGS() > 5 || !IS_STRING_ARG(3)) {
    RAISE_ARGUMENT_ERROR("I2C: wrong arguments");
  }
  RETURN_INT(spms1_script_i2c_write(INT_ARG(1), INT_ARG(2), STRING_ARG(3), STRING_ARG_SIZE(3), INT_ARG(4),
                                    (ARGS() == 5) ? INT_ARG(5) : 0));
}

/* unit, address, how many bytes, timeout in ms: a String, or nil if it failed */
METHOD(c_i2c_read) {
  uint8_t data[I2C_READ_SIZE_MAX];
  int size = (ARGS() == 4) ? INT_ARG(3) : 0;
  if (size < 1 || size > I2C_READ_SIZE_MAX) {
    RAISE_ARGUMENT_ERROR("I2C: 1 to 64 bytes can be read at a time");
  }
  if (spms1_script_i2c_read(INT_ARG(1), INT_ARG(2), data, size, INT_ARG(4)) != size) {
    RETURN_NIL();
  }
  RETURN_STRING(data, size);
}

/* The methods, for the init of either VM */
#define METHODS(define) \
  define(midi_open) \
  define(midi_read) \
  define(uart_open) \
  define(uart_write) \
  define(uart_read) \
  define(uart_available) \
  define(clock) \
  define(gpio_init) \
  define(gpio_read) \
  define(gpio_write) \
  define(adc_init) \
  define(adc_read) \
  define(pwm_set) \
  define(i2c_init) \
  define(i2c_write) \
  define(i2c_read)

#if SPMS1_SCRIPT_VM == SPMS1_SCRIPT_VM_MRUBYC
void mrbc_spms1_script_init(mrbc_vm *vm) {
#define DEFINE(name) mrbc_define_method(vm, mrbc_class_object, "_" #name, c_##name);
  METHODS(DEFINE)
}
#else
/* What is printed is for the editor (spms1_script_print) */
static mrb_value print_value(mrb_state *mrb, mrb_value value) {
  mrb_value string = mrb_obj_as_string(mrb, value);
  spms1_script_print(RSTRING_PTR(string), (int)RSTRING_LEN(string));
  return string;
}

static void puts_value(mrb_state *mrb, mrb_value value, int depth) {
  if (mrb_array_p(value) && depth < 8) {
    for (mrb_int i = 0; i < RARRAY_LEN(value); ++i) {
      puts_value(mrb, RARRAY_PTR(value)[i], depth + 1);
    }
    return;
  }
  mrb_value string = print_value(mrb, value);
  if (RSTRING_LEN(string) == 0 || RSTRING_PTR(string)[RSTRING_LEN(string) - 1] != '\n') {
    spms1_script_print("\n", 1);
  }
}

METHOD(c_puts) {
  for (int i = 0; i < ARGS(); ++i) {
    puts_value(mrb, mrb_get_argv(mrb)[i], 0);
  }
  if (ARGS() == 0) {
    spms1_script_print("\n", 1);
  }
  RETURN_NIL();
}

METHOD(c_print) {
  for (int i = 0; i < ARGS(); ++i) {
    print_value(mrb, mrb_get_argv(mrb)[i]);
  }
  RETURN_NIL();
}

METHOD(c_p) {
  for (int i = 0; i < ARGS(); ++i) {
    print_value(mrb, mrb_inspect(mrb, mrb_get_argv(mrb)[i]));
    spms1_script_print("\n", 1);
  }
  return (ARGS() > 0) ? mrb_get_argv(mrb)[0] : mrb_nil_value();
}

METHOD(c_printf) {
  if (ARGS() > 0) {
    print_value(mrb, mrb_funcall_argv(mrb, self, mrb_intern_lit(mrb, "sprintf"), mrb_get_argc(mrb), mrb_get_argv(mrb)));
  }
  RETURN_NIL();
}

void mrb_spms1_script_init(mrb_state *mrb) {
#define DEFINE(name) mrb_define_method(mrb, mrb->kernel_module, "_" #name, c_##name, MRB_ARGS_ANY());
  METHODS(DEFINE)
  mrb_define_method(mrb, mrb->kernel_module, "puts", c_puts, MRB_ARGS_ANY());
  mrb_define_method(mrb, mrb->kernel_module, "print", c_print, MRB_ARGS_ANY());
  mrb_define_method(mrb, mrb->kernel_module, "p", c_p, MRB_ARGS_ANY());
  mrb_define_method(mrb, mrb->kernel_module, "printf", c_printf, MRB_ARGS_ANY());
}
#endif

#endif  /* SPMS1_SCRIPT */
