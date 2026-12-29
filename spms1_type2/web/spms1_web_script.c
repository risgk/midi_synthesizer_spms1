/*
 * MIDI Synthesizer SPMS-1 (type-2) Web: runs a script of the user on mruby/c in a Web Worker, beside the synth
 *
 * What spms1_script_mrubyc.c is to the sketch, with the hardware and the synth in JavaScript
 * ("spms1_web_script_worker.js"). The worker takes the inputs from the screen between two calls of script_run, so a
 * script gives way after 8 ms too if it calls sleep_ms seldom.
 */
#include "../spms1/spms1_script.h"
#include "../spms1/spms1_synth.h"
#include "../spms1/src/mrubyc/mrubyc.h"

#define IMPORT(name) __attribute__((import_module("env"), import_name(#name))) extern
#define EXPORT(name) __attribute__((export_name(#name)))

IMPORT(js_now_us) uint32_t js_now_us(void);
IMPORT(js_print) void js_print(const void *text, int size);
IMPORT(js_abort) void js_abort(void);
IMPORT(js_midi) int js_midi(const void *data, int size);
IMPORT(js_midi_writable) int js_midi_writable(void);
IMPORT(js_hw) int js_hw(int what, int a, int b, int c);
IMPORT(js_i2c_write) int js_i2c_write(int unit, int address, const void *data, int size);
IMPORT(js_i2c_read) int js_i2c_read(int unit, int address, void *data, int size);

void mrbc_spms1_type2_init(mrbc_vm *vm);
void mrbc_spms1_script_init(mrbc_vm *vm);

/* The VM's memory, the size that the sketch gives it */
#define MEMORY_SIZE (32 * 1024)
#define SLICE_US (8000)
#define LATE_US_MAX (100000)

static uint8_t s_memory[MEMORY_SIZE] __attribute__((aligned(8)));
static uint8_t s_bytecode[128 * 1024] __attribute__((aligned(8)));
static mrbc_vm *s_vm = 0;
static uint32_t s_wake_us = 0;
static uint32_t s_slice_us = 0;

/* Called by all that reaches out of the VM */
static void give_way(void) {
  if (s_vm && js_now_us() - s_slice_us > SLICE_US) {
    s_vm->flag_preemption = 1;
  }
}

static void c_sleep_ms(mrbc_vm *vm, mrbc_value v[], int argc) {
  if (argc != 1 || mrbc_type(v[1]) != MRBC_TT_INTEGER) {
    mrbc_raise(vm, MRBC_CLASS(ArgumentError), "sleep_ms: an Integer is expected");
    return;
  }
  /* From the last wake-up, not from now, so that the tempo does not drift; but not far behind */
  int32_t ms = (int32_t)mrbc_integer(v[1]);
  uint32_t now = js_now_us();
  if ((int32_t)(now - s_wake_us) > LATE_US_MAX) {
    s_wake_us = now;
  }
  s_wake_us += (uint32_t)((ms > 0) ? ms : 0) * 1000;
  vm->flag_preemption = 1;
  SET_NIL_RETURN();
}

int mrbc_hal_write(int fd, const void *buf, int nbytes) {
  js_print(buf, nbytes);
  give_way();
  return nbytes;
}

void mrbc_hal_abort(const char *s) {
  js_abort();
  __builtin_trap();
}

EXPORT(script_buffer) void *script_buffer(void) { return s_bytecode; }
EXPORT(script_buffer_size) int script_buffer_size(void) { return sizeof(s_bytecode); }

/* 0: started, 1: not the bytecode of this mruby/c */
EXPORT(script_start) int script_start(void) {
  mrbc_init_alloc(s_memory, sizeof(s_memory));
  mrbc_init_global();
  mrbc_init_class();
  mrbc_define_method(0, mrbc_class_object, "sleep_ms", c_sleep_ms);
  mrbc_spms1_type2_init(0);
  mrbc_spms1_script_init(0);
  s_vm = mrbc_vm_open(0);
  if (!s_vm || mrbc_load_mrb(s_vm, s_bytecode) != 0) {
    return 1;
  }
  mrbc_vm_begin(s_vm);
  s_wake_us = js_now_us();
  return 0;
}

/* 0: runs on, 1: ended, 2: ended by an exception, which it prints */
EXPORT(script_run) int script_run(void) {
  s_slice_us = js_now_us();
  while (spms1_script_uart_out() >= 0) {
  }
  if ((int32_t)(s_slice_us - s_wake_us) > (1 << 30)) {  /* for one that never sleeps, before the difference wraps around */
    s_wake_us = s_slice_us - LATE_US_MAX - 1;
  }
  if ((int32_t)(s_slice_us - s_wake_us) < 0) {
    return 0;
  }
  s_vm->flag_preemption = 0;
  int ended = mrbc_vm_run(s_vm);
  if (mrbc_israised(s_vm)) {
    mrbc_print_vm_exception(s_vm);
    return 2;
  }
  return ended ? 1 : 0;
}

/* How long until it is to be run again, in us */
EXPORT(script_wait_us) int script_wait_us(void) { return (int)(int32_t)(s_wake_us - js_now_us()); }

EXPORT(script_memory_used) int script_memory_used(void) {
  struct MRBC_ALLOC_STATISTICS statistics;
  mrbc_alloc_statistics(&statistics);
  return (int)statistics.used;
}

EXPORT(script_midi_in) void script_midi_in(int status, int data_1, int data_2) { spms1_script_midi_push(status, data_1, data_2); }
EXPORT(script_midi_is_open) int script_midi_is_open(void) { return g_spms1_script_midi_open; }

/* The synth (spms1_synth.h) */

uint32_t spms1_midi_write(uint8_t port, const uint8_t *data, uint32_t size) {
  give_way();
  return (uint32_t)js_midi(data, (int)size);
}

uint32_t spms1_midi_writable(uint8_t port) { return (uint32_t)js_midi_writable(); }

void spms1_get_status(spms1_status_t *status) {
  static const spms1_status_t s_none = {0};
  *status = s_none;
}

/* The hardware (spms1_script.h) */
static int hw(int what, int a, int b, int c) {
  give_way();
  return js_hw(what, a, b, c);
}

uint64_t spms1_script_time_us(void) {
  static uint64_t s_time = 0;
  give_way();
  s_time += (uint32_t)(js_now_us() - (uint32_t)s_time);
  return s_time;
}

int spms1_script_audio(int data_pin, int bclk_pin, int mute_off_pin, int pwm_l_pin, int pwm_r_pin, int audio) {
  if (audio < 0) {
    return 1;
  }
  const int pwm_pins[] = {pwm_l_pin, pwm_r_pin};
  const int i2s_pins[] = {data_pin, bclk_pin, bclk_pin + 1, mute_off_pin};
  const int *pins = audio ? pwm_pins : i2s_pins;
  int count = audio ? 2 : (mute_off_pin < 0) ? 3 : 4;
  uint32_t used = 0;
  for (int i = 0; i < count; ++i) {
    if (pins[i] < 0 || pins[i] > 28 || (used >> pins[i] & 1)) {
      return 0;
    }
    used |= 1u << pins[i];
  }
  return hw(7, (int)used, 0, 0) == 0;
}

/* Nothing is connected to it: here only its pins */
int spms1_script_uart_begin(int tx_pin, int rx_pin, int speed) { return hw(8, tx_pin, rx_pin, 0); }

int spms1_script_gpio_init(int pin, int flags) { return hw(0, pin, flags, 0); }
int spms1_script_gpio_read(int pin) { return hw(1, pin, 0, 0); }
int spms1_script_gpio_write(int pin, int value) { return hw(2, pin, value, 0); }
int spms1_script_adc_init(int pin) { return hw(3, pin, 0, 0); }
int spms1_script_adc_read(int pin) { return hw(4, pin, 0, 0); }
int spms1_script_pwm_set(int pin, int frequency, int duty) { return hw(5, pin, frequency, duty); }
int spms1_script_i2c_init(int unit, int frequency, int sda_pin, int scl_pin) { return hw(6, unit, sda_pin, scl_pin); }

int spms1_script_i2c_write(int unit, int address, const uint8_t *data, int size, int timeout_ms, int nostop) {
  give_way();
  return js_i2c_write(unit, address, data, size);
}

int spms1_script_i2c_read(int unit, int address, uint8_t *data, int size, int timeout_ms) {
  give_way();
  return js_i2c_read(unit, address, data, size);
}
