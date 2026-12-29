/*
 * MIDI Synthesizer SPMS-1 (type-2): the hardware of the board for a script of the user (spms1_script.h), by the Pico SDK
 *
 * A pin that something else has taken (the audio, UART MIDI, Debug Print) is refused, by its function: that of a pin
 * which nothing has touched since the reset is NULL.
 */
#include "spms1_script_vm.h"

#if defined(SPMS1_SCRIPT) && defined(ARDUINO_ARCH_RP2040)

#include "spms1_script.h"
#include "spms1_synth.h"

#include "hardware/adc.h"
#include "hardware/clocks.h"
#include "hardware/exception.h"
#include "hardware/flash.h"
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "hardware/pwm.h"
#include "hardware/sync.h"
#include "hardware/watchdog.h"
#include "pico/time.h"

#define SLICE_US (2000)
#define LED_PIN (25)
#define GPIO_FLAG_OUT (0x02)
#define GPIO_FLAG_PULL_UP (0x08)
#define GPIO_FLAG_PULL_DOWN (0x10)
#define GPIO_FLAG_OPEN_DRAIN (0x20)

static uint32_t s_pins = 0;        /* those of the script */
static uint32_t s_open_drain = 0;
static uint32_t s_pwm_slices = 0;
static uint32_t s_i2c_units = 0;

volatile int8_t g_spms1_script_gave_way = 0;
static volatile int8_t *s_flag_preemption = 0;
static repeating_timer_t s_timer;
static bool s_timer_runs = false;

/* The VM cannot stop in C, nor mruby in a block that C calls, as that of Array#sort, so one run that goes on is a crash after a
   while */
#define STUCK_US (10000000)
volatile uint16_t g_spms1_script_in_vm = 0;
static void crashed(void);

static bool give_way(repeating_timer_t *timer) {
  uint16_t slices = g_spms1_script_in_vm;
  if (slices) {  /* the run began this many slices ago, and 1 */
    if (slices > STUCK_US / SLICE_US) {
      crashed();
    }
    g_spms1_script_in_vm = slices + 1;
  }
  g_spms1_script_gave_way = 1;
  *s_flag_preemption = 1;
  return true;
}

/* A crash while a script runs, which may be its doing: the device starts again without it, so that another can be sent, or the
   one kept be erased, and does not crash from each power-on on. The mark is in a register that only a power-on clears. */
#define CRASHED_MARK (0x53637231u)
static volatile bool s_runs = false;
static bool s_by_script = false;  /* there is a script, so what the pins are for is for it to say */

static void __attribute__((used)) crashed(void) {
  if (s_runs) {
    watchdog_hw->scratch[0] = CRASHED_MARK;
    watchdog_reboot(0, 0, 0);
  }
  for (;;) {
    tight_loop_contents();
  }
}

/* The stack may be what it crashed by (see below), so on another one, without a limit */
static void __attribute__((naked)) hard_fault(void) {
  __asm volatile(
      "movs r0, #0\n"
      "msr msplim, r0\n"
      "ldr r0, =__StackTop\n"
      "mov sp, r0\n"
      "b crashed\n"
      ".ltorg\n");
}

/* mruby calls itself in C, deeper than the 4 KB of the stack of this core go: it has its own, which it cannot go below */
#if SPMS1_SCRIPT_VM == SPMS1_SCRIPT_VM_MRUBY
#define VM_STACK_SIZE (16 * 1024)
static uint8_t s_vm_stack[VM_STACK_SIZE] __attribute__((aligned(8)));

static void __attribute__((naked, noinline)) call_on_stack(void (*function)(uint32_t), uint32_t value, uint8_t *top, uint8_t *bottom) {
  __asm volatile(
      "push {r4, r5, r6, lr}\n"
      "mrs r5, msplim\n"
      "movs r6, #0\n"
      "msr msplim, r6\n"
      "mov r4, sp\n"
      "mov sp, r2\n"
      "msr msplim, r3\n"
      "mov r3, r0\n"
      "mov r0, r1\n"
      "blx r3\n"
      "msr msplim, r6\n"
      "mov sp, r4\n"
      "msr msplim, r5\n"
      "pop {r4, r5, r6, pc}\n");
}

void spms1_script_call_on_vm_stack(void (*function)(uint32_t), uint32_t value) {
  call_on_stack(function, value, s_vm_stack + sizeof(s_vm_stack), s_vm_stack);
}
#endif

int spms1_script_port_crashed(void) {
  static bool s_handled = false;
  if (!s_handled) {
    s_handled = true;
    exception_set_exclusive_handler(HARDFAULT_EXCEPTION, hard_fault);
#if !defined(__riscv)
    /* Below the stack of this core is that of the synth's: going over it is to be a crash at once */
    extern char __StackOneTop;
    __asm volatile("msr msplim, %0" : : "r"(&__StackOneTop));
#endif
  }
  s_by_script = true;
  if (watchdog_hw->scratch[0] == CRASHED_MARK) {
    watchdog_hw->scratch[0] = 0;
    return 1;
  }
  s_runs = true;  /* from the load on */
  return 0;
}

static void set_uart(int tx_pin, int rx_pin, int speed);

void spms1_script_port_init(volatile int8_t *flag_preemption) {
  set_uart(-1, -1, 0);  /* the script starts it, if it wants it */
  s_flag_preemption = flag_preemption;
  s_timer_runs = add_repeating_timer_us(-SLICE_US, give_way, 0, &s_timer);
}

void spms1_script_port_reset(void) {
  s_runs = false;
  if (s_timer_runs) {
    cancel_repeating_timer(&s_timer);
    s_timer_runs = false;
  }
  for (uint slice = 0; slice < NUM_PWM_SLICES; ++slice) {
    if (s_pwm_slices & (1u << slice)) {
      pwm_set_enabled(slice, false);
    }
  }
  for (uint unit = 0; unit < 2; ++unit) {
    if (s_i2c_units & (1u << unit)) {
      i2c_deinit(unit ? i2c1 : i2c0);
    }
  }
  for (uint pin = 0; pin <= 28; ++pin) {
    if (!(s_pins & (1u << pin))) {
      continue;
    }
    if (pin == LED_PIN) {  /* on, as the sketch has it */
      gpio_init(pin);
      gpio_set_dir(pin, true);
      gpio_put(pin, true);
    } else {
      gpio_deinit(pin);
      gpio_disable_pulls(pin);
    }
  }
  s_pins = 0;
  s_open_drain = 0;
  s_pwm_slices = 0;
  s_i2c_units = 0;
}

/* The audio output */
static spms1_config_t s_audio_default = SPMS1_CONFIG_DEFAULT;
static spms1_config_t s_audio;
static bool s_audio_runs = false;

void spms1_script_audio_default(const spms1_config_t *config) {
  s_audio_default = *config;
  if (!config->keep_system_clock) {  /* what comes after this takes its speed from that clock */
    s_audio = *config;
    s_audio_runs = spms1_start(config);
  }
}

static bool set_audio(const spms1_config_t *config) {
  if (!(s_audio_runs ? spms1_set_audio(config) : spms1_start(config))) {
    return false;
  }
  s_audio = *config;
  s_audio_runs = true;
  return true;
}

static bool is_of_audio(int pin) {
  return s_audio_runs && (s_audio.pwm_audio ? (pin == s_audio.pwm_l_pin || pin == s_audio.pwm_r_pin)
                                            : (pin == s_audio.i2s_data_pin || pin == s_audio.i2s_bclk_pin ||
                                               pin == s_audio.i2s_bclk_pin + 1 || pin == s_audio.i2s_mute_off_pin));
}

/* Whether the pin is one that nothing has */
static bool is_free(int pin) {
  return pin >= 0 && pin <= 28 && !(pin >= 23 && pin <= 25) && gpio_get_function((uint)pin) == GPIO_FUNC_NULL;
}

static bool audio_can_have(int pin) { return is_of_audio(pin) || is_free(pin); }

static bool pwm_audio_can_have(int pin) {
  return audio_can_have(pin) && !(s_pwm_slices & (1u << pwm_gpio_to_slice_num((uint)pin)));
}

int spms1_script_audio(int data_pin, int bclk_pin, int mute_off_pin, int pwm_l_pin, int pwm_r_pin, int audio) {
  spms1_config_t config = s_audio_default;
  if (audio >= 0) {
    config.pwm_audio = (audio == 1);
    if (config.pwm_audio) {
      config.pwm_l_pin = (uint8_t)pwm_l_pin;
      config.pwm_r_pin = (uint8_t)pwm_r_pin;
    } else {
      config.i2s_data_pin = (uint8_t)data_pin;
      config.i2s_bclk_pin = (uint8_t)bclk_pin;
      config.i2s_mute_off_pin = (int8_t)mute_off_pin;
    }
  }
  if (config.pwm_audio) {
    int l = config.pwm_l_pin;
    int r = config.pwm_r_pin;
    if (!pwm_audio_can_have(l) || !pwm_audio_can_have(r) || ((l ^ r) & 15) == 0) {  /* two pins 16 apart are of one output */
      return 0;
    }
  } else {
    int data = config.i2s_data_pin;
    int bclk = config.i2s_bclk_pin;
    int mute_off = config.i2s_mute_off_pin;
    if (!audio_can_have(data) || !audio_can_have(bclk) || !audio_can_have(bclk + 1) || data == bclk || data == bclk + 1 ||
        (mute_off >= 0 && (!audio_can_have(mute_off) || mute_off == data || mute_off == bclk || mute_off == bclk + 1))) {
      return 0;
    }
  }
  return set_audio(&config);
}

/* UART MIDI */
static void (*s_uart_set)(int tx_pin, int rx_pin, int speed) = 0;
static int s_uart_default_tx_pin = -1;
static int s_uart_default_rx_pin = -1;
static int s_uart_tx_pin = -1;  /* -1: it does not run */
static int s_uart_rx_pin = -1;
static int s_uart_speed = 0;

void spms1_script_uart_midi(int tx_pin, int rx_pin, void (*set)(int tx_pin, int rx_pin, int speed)) {
  s_uart_default_tx_pin = tx_pin;
  s_uart_default_rx_pin = rx_pin;
  s_uart_set = set;
}

static void set_uart(int tx_pin, int rx_pin, int speed) {
  if (s_uart_set && (tx_pin != s_uart_tx_pin || rx_pin != s_uart_rx_pin || speed != s_uart_speed)) {
    s_uart_set(tx_pin, rx_pin, speed);
    s_uart_tx_pin = tx_pin;
    s_uart_rx_pin = rx_pin;
    s_uart_speed = speed;
  }
}

static bool uart_can_have(int pin) {
  return (s_uart_tx_pin >= 0 && (pin == s_uart_tx_pin || pin == s_uart_rx_pin)) || is_free(pin);
}

int spms1_script_uart_begin(int tx_pin, int rx_pin, int speed) {
  if (!s_uart_set) {
    return 1;
  }
  if (tx_pin < 0) {
    tx_pin = (s_uart_tx_pin >= 0) ? s_uart_tx_pin : s_uart_default_tx_pin;
  }
  if (rx_pin < 0) {
    rx_pin = (s_uart_tx_pin >= 0) ? s_uart_rx_pin : s_uart_default_rx_pin;
  }
  if (tx_pin == rx_pin || !uart_can_have(tx_pin) || !uart_can_have(rx_pin)) {
    return -1;
  }
  if (speed == 0) {
    speed = s_uart_speed ? s_uart_speed : SPMS1_SCRIPT_UART_SPEED;
  }
  set_uart(tx_pin, rx_pin, speed);
  return 0;
}

/* Those of the sketch, without a script. With one, also once it has stopped, only what it has started itself: what it has on the
   pins is not known here */
void spms1_script_ports_run(void) {
  if (!g_spms1_script_stopped || s_by_script) {
    return;
  }
  if (!s_audio_runs) {
    spms1_script_audio(0, 0, 0, 0, 0, -1);
  }
  if (s_uart_tx_pin < 0) {
    spms1_script_uart_begin(-1, -1, SPMS1_SCRIPT_UART_SPEED);
  }
}

void spms1_script_ports_none(void) {
  s_by_script = false;
  if (s_audio_runs) {
    spms1_script_audio(0, 0, 0, 0, 0, -1);
  }
  if (s_uart_tx_pin >= 0) {
    spms1_script_uart_begin(s_uart_default_tx_pin, s_uart_default_rx_pin, SPMS1_SCRIPT_UART_SPEED);
  }
}

uint64_t spms1_script_time_us(void) { return time_us_64(); }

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
  s_i2c_units |= 1u << unit;
  gpio_set_function((uint)sda_pin, GPIO_FUNC_I2C);
  gpio_set_function((uint)scl_pin, GPIO_FUNC_I2C);
  gpio_pull_up((uint)sda_pin);
  gpio_pull_up((uint)scl_pin);
  return 0;
}

int spms1_script_i2c_write(int unit, int address, const uint8_t *data, int size, int timeout_ms, int nostop) {
  if (size == 0) {
    return 0;
  }
  return i2c_write_timeout_us(unit ? i2c1 : i2c0, (uint8_t)address, data, (size_t)size, nostop != 0, (uint)timeout_ms * 1000);
}

int spms1_script_i2c_read(int unit, int address, uint8_t *data, int size, int timeout_ms) {
  return i2c_read_timeout_us(unit ? i2c1 : i2c0, (uint8_t)address, data, (size_t)size, false, (uint)timeout_ms * 1000);
}

extern uint8_t __flash_binary_end;
uint32_t spms1_flash_programs_offset(void);  /* spms1_synth.cpp, not in the API */

const uint8_t *spms1_script_flash(void) {
  uintptr_t start = (uintptr_t)XIP_BASE + spms1_flash_programs_offset() - SPMS1_SCRIPT_FLASH_SIZE;
  return ((uintptr_t)&__flash_binary_end <= start) ? (const uint8_t *)start : 0;
}

/* Each stops this core and its interrupts, for about 50 ms an erase, but not the synth */
static void flash_erase_sector(uint32_t offset) {
  spms1_flash_begin();
  uint32_t interrupts_were = save_and_disable_interrupts();
  flash_range_erase(offset, FLASH_SECTOR_SIZE);
  restore_interrupts(interrupts_were);
  spms1_flash_end();
}

static void flash_program(uint32_t offset, const uint8_t *data, uint32_t size) {
  spms1_flash_begin();
  uint32_t interrupts_were = save_and_disable_interrupts();
  flash_range_program(offset, data, size);
  restore_interrupts(interrupts_were);
  spms1_flash_end();
}

/* The first page is written last, so that a write cut off leaves no script */
void spms1_script_flash_write(const uint8_t *page, const uint8_t *data, uint32_t size) {
  const uint8_t *flash = spms1_script_flash();
  if (!flash || size > SPMS1_SCRIPT_FLASH_SIZE - FLASH_PAGE_SIZE) {
    return;
  }
  uint32_t offset = (uint32_t)((uintptr_t)flash - (uintptr_t)XIP_BASE);
  for (uint32_t i = 0; i < FLASH_PAGE_SIZE + size; i += FLASH_SECTOR_SIZE) {
    flash_erase_sector(offset + i);
  }
  if (!page) {
    return;
  }
  for (uint32_t i = 0; i < size; i += FLASH_PAGE_SIZE) {
    flash_program(offset + FLASH_PAGE_SIZE + i, data + i, FLASH_PAGE_SIZE);
  }
  flash_program(offset, page, FLASH_PAGE_SIZE);
}

#endif  /* SPMS1_SCRIPT, on the board */
