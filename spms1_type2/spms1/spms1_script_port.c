/*
 * MIDI Synthesizer SPMS-1 (type-2): the hardware of the board for a script of the user (spms1_script.h), by the Pico SDK
 *
 * A pin that something else has taken (the audio, UART MIDI, Debug Print) is refused, by its function: that of a pin
 * which nothing has touched since the reset is NULL.
 */
#include "spms1_sequencer.h"

#if defined(SPMS1_SCRIPT) && defined(ARDUINO_ARCH_RP2040)

#include "spms1_script.h"

#include "hardware/adc.h"
#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "hardware/pwm.h"
#include "pico/time.h"

#define SLICE_US (2000)
#define LINE_SIZE (64)
#define LED_PIN (25)
#define GPIO_FLAG_OUT (0x02)
#define GPIO_FLAG_PULL_UP (0x08)
#define GPIO_FLAG_PULL_DOWN (0x10)
#define GPIO_FLAG_OPEN_DRAIN (0x20)

static uint32_t s_pins = 0;        /* those of the script */
static uint32_t s_open_drain = 0;
static uint32_t s_pwm_slices = 0;

volatile int8_t g_spms1_script_gave_way = 0;
static volatile int8_t *s_flag_preemption = 0;
static repeating_timer_t s_timer;

static bool give_way(repeating_timer_t *timer) {
  g_spms1_script_gave_way = 1;
  *s_flag_preemption = 1;
  return true;
}

void spms1_script_port_init(volatile int8_t *flag_preemption) {
  s_flag_preemption = flag_preemption;
  add_repeating_timer_us(-SLICE_US, give_way, 0, &s_timer);
}

static char s_line[LINE_SIZE] = "";
static char s_next_line[LINE_SIZE];
static int s_next_size = 0;

int mrbc_hal_write(int fd, const void *buf, int nbytes) {
  for (int i = 0; i < nbytes; ++i) {
    char c = ((const char *)buf)[i];
    if (c == '\n') {
      for (int j = 0; j < s_next_size; ++j) {
        s_line[j] = s_next_line[j];
      }
      s_line[s_next_size] = 0;
      s_next_size = 0;
    } else if (s_next_size < LINE_SIZE - 1 && c >= ' ' && c <= '~') {
      s_next_line[s_next_size++] = c;
    }
  }
  return nbytes;
}

const char *spms1_script_last_line(void) { return s_line; }

static int take_pin(int pin) {
  if (pin < 0 || pin > 28 || pin == 23 || pin == 24) {
    return -1;
  }
  if (!(s_pins & (1u << pin)) && pin != LED_PIN && gpio_get_function((uint)pin) != GPIO_FUNC_NULL) {
    return -1;
  }
  s_pins |= 1u << pin;
  return 0;
}

int spms1_script_gpio_init(int pin, int flags) {
  if (take_pin(pin) < 0) {
    return -1;
  }
  gpio_init((uint)pin);
  gpio_set_pulls((uint)pin, (flags & GPIO_FLAG_PULL_UP) != 0, (flags & GPIO_FLAG_PULL_DOWN) != 0);
  s_open_drain &= ~(1u << pin);
  if (flags & GPIO_FLAG_OPEN_DRAIN) {
    s_open_drain |= 1u << pin;
  } else {
    gpio_set_dir((uint)pin, (flags & GPIO_FLAG_OUT) != 0);
  }
  return 0;
}

int spms1_script_gpio_read(int pin) { return gpio_get((uint)pin) ? 1 : 0; }

int spms1_script_gpio_write(int pin, int value) {
  if (s_open_drain & (1u << pin)) {
    gpio_set_dir((uint)pin, value == 0);  /* low, or let go */
  } else {
    gpio_put((uint)pin, value != 0);
  }
  return 0;
}

int spms1_script_adc_init(int pin) {
  static bool s_ready = false;
  if (pin < 26 || take_pin(pin) < 0) {
    return -1;
  }
  if (!s_ready) {
    s_ready = true;
    adc_init();
  }
  adc_gpio_init((uint)pin);
  return 0;
}

int spms1_script_adc_read(int pin) {
  adc_select_input((uint)(pin - 26));
  return adc_read();
}

int spms1_script_pwm_set(int pin, int frequency, int duty) {
  if (pin < 0 || pin > 28) {
    return -1;
  }
  /* A slice has two pins, and one frequency: that of PWM audio is not to be touched */
  uint slice = pwm_gpio_to_slice_num((uint)pin);
  if (!(s_pwm_slices & (1u << slice)) && (pwm_hw->slice[slice].csr & PWM_CH0_CSR_EN_BITS)) {
    return -1;
  }
  if (take_pin(pin) < 0) {
    return -1;
  }
  s_pwm_slices |= 1u << slice;
  if (frequency <= 0) {
    pwm_set_gpio_level((uint)pin, 0);
    gpio_set_function((uint)pin, GPIO_FUNC_PWM);
    return 0;
  }
  uint32_t clock = clock_get_hz(clk_sys);
  uint32_t divider = clock / ((uint32_t)frequency * 65536u) + 1;
  if (divider > 255) {
    divider = 255;
  }
  uint32_t period = clock / divider / (uint32_t)frequency;
  period = (period < 2) ? 2 : (period > 65535) ? 65535 : period;
  duty = (duty < 0) ? 0 : (duty > 10000) ? 10000 : duty;
  pwm_set_clkdiv_int_frac(slice, (uint8_t)divider, 0);
  pwm_set_wrap(slice, (uint16_t)(period - 1));
  pwm_set_gpio_level((uint)pin, (uint16_t)((uint64_t)period * (uint32_t)duty / 10000));
  pwm_set_enabled(slice, true);
  gpio_set_function((uint)pin, GPIO_FUNC_PWM);
  return 0;
}

int spms1_script_i2c_init(int unit, int frequency, int sda_pin, int scl_pin) {
  if (unit == 1 && sda_pin < 0 && scl_pin < 0) {
    sda_pin = 6;
    scl_pin = 7;
  }
  /* SDA is on GP0, 4, 8, ... of I2C0 and GP2, 6, 10, ... of I2C1, and SCL on the pin after each */
  if (sda_pin < 0 || scl_pin < 0 || (sda_pin & 3) != unit * 2 || (scl_pin & 3) != unit * 2 + 1 || frequency <= 0) {
    return -1;
  }
  if (take_pin(sda_pin) < 0 || take_pin(scl_pin) < 0) {
    return -1;
  }
  i2c_init(unit ? i2c1 : i2c0, (uint)frequency);
  gpio_set_function((uint)sda_pin, GPIO_FUNC_I2C);
  gpio_set_function((uint)scl_pin, GPIO_FUNC_I2C);
  gpio_pull_up((uint)sda_pin);
  gpio_pull_up((uint)scl_pin);
  return 0;
}

int spms1_script_i2c_write(int unit, int address, const uint8_t *data, int size, int timeout_ms) {
  if (size == 0) {
    return 0;
  }
  return i2c_write_timeout_us(unit ? i2c1 : i2c0, (uint8_t)address, data, (size_t)size, false, (uint)timeout_ms * 1000);
}

int spms1_script_i2c_read(int unit, int address, uint8_t *data, int size, int timeout_ms) {
  return i2c_read_timeout_us(unit ? i2c1 : i2c0, (uint8_t)address, data, (size_t)size, false, (uint)timeout_ms * 1000);
}

#endif  /* SPMS1_SCRIPT, on the board */
