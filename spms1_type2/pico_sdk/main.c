/*
 * MIDI Synthesizer SPMS-1 (type-2): the program on core 0 without Arduino, on the Pico SDK alone, which passes
 * MIDI on to the synth
 *
 * It does what the sketch, "spms1/spms1.ino", does: USB MIDI, UART MIDI, and the load of the synth on
 * the USB serial. The synth, on core 1, is spms1_synth.cpp, and all this program knows of it is its API, spms1_synth.h.
 */
#include <stdio.h>
#include "hardware/gpio.h"
#include "hardware/uart.h"
#include "pico/bootrom.h"
#include "pico/stdlib.h"
#include "tusb.h"
#include "spms1_synth.h"
#if defined(SPMS1_USE_TEST_SEQUENCER)
#include "spms1_sequencer.h"
#endif

#define UART_MIDI        uart1
#define UART_MIDI_SPEED  (31250)
#define UART_MIDI_TX_PIN (4)
#define UART_MIDI_RX_PIN (5)

/* for Pimoroni Pico Audio Pack (PIM544) */
#define I2S_DATA_PIN         (9)
#define I2S_BCLK_PIN         (10)  /* LRCLK is I2S_BCLK_PIN + 1 */
#define I2S_DAC_MUTE_OFF_PIN (22)  /* -1 if GP22 is used for something else */

/* PWM audio: for Pimoroni Pico VGA Demo Base (PIM553) */
#define PWM_AUDIO_L_PIN (28)
#define PWM_AUDIO_R_PIN (27)

#define PRINT_INTERVAL_US (256000)  /* about the sketch's */

static uint32_t min_u32(uint32_t a, uint32_t b) {
  return a < b ? a : b;
}

/* The bytes in, as many as the synth has room for; the rest waits in TinyUSB (so that the USB host waits too)
   or in the UART's FIFO. */
static void usb_midi_in(void) {
  uint8_t bytes[64];
  uint32_t size = min_u32(spms1_midi_writable(SPMS1_MIDI_PORT_USB), sizeof(bytes));
  if (size > 0) {
    spms1_midi_write(SPMS1_MIDI_PORT_USB, bytes, tud_midi_stream_read(bytes, size));
  }
}

static void uart_midi_in(void) {
  while (spms1_midi_writable(SPMS1_MIDI_PORT_UART) > 0 && uart_is_readable(UART_MIDI)) {
    uint8_t byte = uart_getc(UART_MIDI);
    spms1_midi_write(SPMS1_MIDI_PORT_UART, &byte, 1);
  }
}

/* What the synth sends back (a Dump), a few messages at a time, as there is room for them. */
typedef struct {
  uint8_t  bytes[SPMS1_MIDI_READ_SIZE];
  uint32_t size;
  uint32_t sent;
} midi_out_t;

static bool midi_out_waiting(midi_out_t *out, uint8_t port) {
  if (out->sent == out->size) {
    out->size = spms1_midi_read(port, out->bytes, sizeof(out->bytes));
    out->sent = 0;
  }
  return out->sent < out->size;
}

static void usb_midi_out(void) {
  static midi_out_t out;
  if (midi_out_waiting(&out, SPMS1_MIDI_PORT_USB)) {
    out.sent += tud_midi_stream_write(0, &out.bytes[out.sent], out.size - out.sent);
  }
}

static void uart_midi_out(void) {
  static midi_out_t out;
  while (midi_out_waiting(&out, SPMS1_MIDI_PORT_UART) && uart_is_writable(UART_MIDI)) {
    uart_get_hw(UART_MIDI)->dr = out.bytes[out.sent++];
  }
}

#if defined(SPMS1_USE_TEST_SEQUENCER)
static uint32_t sequencer_max_us = 0;
#endif

void spms1_get_patch_name(int32_t program, char *name);  /* 32 characters, no NUL; not in the API yet */

/* A report to the USB serial, whole or not at all, if the host is not reading: the same one, written over in place, as
   the Debug Print of the sketch. */
static void print_status(void) {
  spms1_status_t status;
  spms1_get_status(&status);
  static int32_t gc_roots_max = 0;
  if (status.gc_roots > gc_roots_max) {
    gc_roots_max = status.gc_roots;
  }

  char sequencer[32] = "";
#if defined(SPMS1_USE_TEST_SEQUENCER)
  snprintf(sequencer, sizeof(sequencer), "  seq %d %lu", (int)g_spms1_sequencer_stopped, (unsigned long)sequencer_max_us);
  sequencer_max_us = 0;
#endif

  char text[CFG_TUD_CDC_TX_BUFSIZE + 1];
  int size = snprintf(text, sizeof(text),
                      "\033[1;1H\033[Kmin %lu\033[2;1H\033[Kmax %lu"
                      "\033[3;1H\033[Kgc roots %ld peak %ld  midi queue %lu\r\n"
                      "\033[4;1H\033[Kunderruns %lu  clock %lu%s\r\n",
                      (unsigned long)status.min_us, (unsigned long)status.max_us,
                      (long)status.gc_roots, (long)gc_roots_max, (unsigned long)status.midi_waiting_max,
                      (unsigned long)status.underruns, (unsigned long)status.system_clock_khz, sequencer);
  if (status.raise_class) {
    size += snprintf(text + size, sizeof(text) - size, "\033[5;1H\033[K\033[6;1H\033[Kraise %s: %s\r\n",
                     status.raise_class, status.raise_message ? status.raise_message : "");
  } else {
    /* The name of the patch, and that of one of the programs #0-7 in turn */
    static int program = 0;
    program = (program + 1) & 7;
    char patch_name[33] = "";
    char program_name[33] = "";
    spms1_get_patch_name(-1, patch_name);
    spms1_get_patch_name(program, program_name);
    size += snprintf(text + size, sizeof(text) - size,
                     "\033[5;1H\033[K\033[6;1H\033[Kpatch %.32s\r\n\033[%02d;1H\033[K#%d %.32s\r\n",
                     patch_name, 7 + program, program, program_name);
  }
  if (size > (int)sizeof(text) - 1) {
    size = sizeof(text) - 1;
  }
  if (tud_cdc_write_available() >= (uint32_t)size) {
    tud_cdc_write(text, (uint32_t)size);
    tud_cdc_write_flush();
  }
}

/* The USB serial opened and closed at 1200 baud: to BOOTSEL, for a new UF2, as the sketch does. */
void tud_cdc_line_state_cb(uint8_t itf, bool dtr, bool rts) {
  (void)rts;
  cdc_line_coding_t coding;
  tud_cdc_n_get_line_coding(itf, &coding);
  if (!dtr && coding.bit_rate == 1200) {
    reset_usb_boot(0, 0);
  }
}

int main(void) {
  /* First, as it may set the system clock, which the UART's speed comes from */
  const spms1_config_t config = {I2S_DATA_PIN, I2S_BCLK_PIN, I2S_DAC_MUTE_OFF_PIN,
                                 PWM_AUDIO_L_PIN, PWM_AUDIO_R_PIN, SPMS1_KEEP_SYSTEM_CLOCK, 0};
  bool started = spms1_start(&config);

  const tusb_rhport_init_t usb = {.role = TUSB_ROLE_DEVICE, .speed = TUSB_SPEED_AUTO};
  tusb_init(BOARD_TUD_RHPORT, &usb);

  uart_init(UART_MIDI, UART_MIDI_SPEED);
  gpio_set_function(UART_MIDI_TX_PIN, GPIO_FUNC_UART);
  gpio_set_function(UART_MIDI_RX_PIN, GPIO_FUNC_UART);
  gpio_pull_up(UART_MIDI_RX_PIN);

#if defined(PICO_SMPS_MODE_PIN)
  gpio_init(PICO_SMPS_MODE_PIN);  /* the power supply in its mode of less noise */
  gpio_set_dir(PICO_SMPS_MODE_PIN, GPIO_OUT);
  gpio_put(PICO_SMPS_MODE_PIN, true);
#endif
#if defined(PICO_DEFAULT_LED_PIN)
  gpio_init(PICO_DEFAULT_LED_PIN);  /* on if the synth has started */
  gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
  gpio_put(PICO_DEFAULT_LED_PIN, started);
#endif

#if defined(SPMS1_USE_TEST_SEQUENCER)
  spms1_sequencer_init();
#endif

  uint32_t print_us = time_us_32();
  for (;;) {
    spms1_task();  /* writes a Save to the flash */
    tud_task();
    usb_midi_in();
    usb_midi_out();
    uart_midi_in();
    uart_midi_out();
#if defined(SPMS1_USE_TEST_SEQUENCER)
    uint32_t sequencer_start_us = time_us_32();
    spms1_sequencer_run(sequencer_start_us);
    uint32_t sequencer_us = time_us_32() - sequencer_start_us;
    if (sequencer_us > sequencer_max_us) {
      sequencer_max_us = sequencer_us;
    }
#endif
    if (time_us_32() - print_us >= PRINT_INTERVAL_US) {
      print_us += PRINT_INTERVAL_US;
      print_status();
    }
  }
}
