/*
 * MIDI Synthesizer SPMS-1 (type-2): the synth as a part of another program (a trial)
 *
 * The synth runs by itself on core 1, and everything it does is asked for in MIDI, as bytes: notes,
 * CCs, a patch (NRPN or SysEx), Program Change, Save. Core 0 is the program's, in C, C++ or Ruby
 * (mruby/c, PicoRuby), which needs only the functions here:
 *
 *   spms1_config_t config = SPMS1_CONFIG_DEFAULT;
 *   spms1_start(&config);
 *   const uint8_t note_on[3] = {0x90, 60, 100};
 *   spms1_midi_write(SPMS1_MIDI_PORT_USB, note_on, 3);
 *   for (;;) { spms1_task(); ... }
 *
 * and spms1_task called often, in its loop. None but these two waits. On the device, spms1_synth.cpp
 * has them, on Arduino-Pico or on the Pico SDK alone ("pico_sdk/CMakeLists.txt"); in the simulators and
 * SPMS-1 Web, spms1_synth_host.h.
 */
#ifndef SPMS1_SYNTH_H
#define SPMS1_SYNTH_H

#include <stdint.h>

/* The audio output, chosen when the synth is built (the device) */
//#define SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S

/* Both outputs built in, and the one of the config (pwm_audio) used: the choice above is then only that of the default. The
   sketch has both, so that a script can choose */
#if defined(ARDUINO) && !defined(SPMS1_PWM_AUDIO_BY_CONFIG)
#define SPMS1_PWM_AUDIO_BY_CONFIG
#endif

#if defined(SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S)
#define SPMS1_PWM_AUDIO_DEFAULT (1)
#else
#define SPMS1_PWM_AUDIO_DEFAULT (0)
#endif

/* The system clock with I2S: 1 leaves it as it is, 150 MHz as the RP2350 is rated for, and 0 sets it to
   153.6 MHz (see spms1_start); PWM audio always leaves it */
#define SPMS1_KEEP_SYSTEM_CLOCK (1)

/* Without Save and Clear, which then do nothing, and with nothing read from the flash as a program: for a
   program that has the end of the flash for itself, a file system say (the device) */
//#define SPMS1_NO_SAVE

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  uint8_t i2s_data_pin;
  uint8_t i2s_bclk_pin;      /* LRCLK is the pin after it */
  int8_t  i2s_mute_off_pin;  /* set high once the output has started; -1 for none */
  uint8_t pwm_l_pin;         /* for PWM audio */
  uint8_t pwm_r_pin;
  uint8_t keep_system_clock; /* with I2S, 1 to leave the system clock as it is (see spms1_start) */
  uint8_t pwm_audio;         /* with SPMS1_PWM_AUDIO_BY_CONFIG, 1 for PWM audio and 0 for I2S */
} spms1_config_t;

/* Pimoroni Pico Audio Pack (PIM544), and Pico VGA Demo Base (PIM553) for PWM */
#define SPMS1_CONFIG_DEFAULT {9, 10, 22, 28, 27, SPMS1_KEEP_SYSTEM_CLOCK, SPMS1_PWM_AUDIO_DEFAULT}

/* Starts the synth on core 1, and waits until it is ready to play: 1, or 0 if it is not in time.
   Once it runs, a call does nothing and gives 1. It leaves the system clock as it is, 150 MHz
   (a slower one is too slow for the synth). A sample is then 3125 cycles: with PWM audio,
   5 PWM periods of 625; with I2S, LRCLK is exact, and BCLK, of 48 or 49 cycles, goes through the same
   pattern each sample, so what that adds is at multiples of 48 kHz. With I2S and keep_system_clock 0, it sets the
   clock to 153.6 MHz, 3200 cycles a sample: start it before what takes its speed from that clock (a UART,
   I2C). */
int spms1_start(const spms1_config_t *config);

/* Another audio output, or other pins, once the synth runs, which then plays on: 1, or 0 if it could not. The pins of the one before
   are let go. The same as now does nothing. With SPMS1_PWM_AUDIO_BY_CONFIG, on the device, from core 0 only. */
int spms1_set_audio(const spms1_config_t *config);

/* The MIDI inputs, which the synth merges by the message: a message on one may come while another's
   is not complete. For each, one core or thread writes. */
#define SPMS1_MIDI_PORT_USB       (0)  /* or the only one of a host */
#define SPMS1_MIDI_PORT_UART      (1)
#define SPMS1_MIDI_PORT_SCRIPT (2)
#define SPMS1_MIDI_PORTS          (3)

/* How many bytes fit now, and a write of as many of the size bytes as fit: gives how many were taken. The
   bytes of a message may come in several writes. To send a message whole or not at all, see that it fits. */
uint32_t spms1_midi_writable(uint8_t port);
uint32_t spms1_midi_write(uint8_t port, const uint8_t *data, uint32_t size);

/* What the synth sends back, to the port that asked for it: a Dump (NRPN 117/6), a few messages a
   call, whole ones. Gives their size, 0 for none. size: SPMS1_MIDI_READ_SIZE at least. The simulators and Web
   have none. */
#define SPMS1_MIDI_READ_SIZE (128)
uint32_t spms1_midi_read(uint8_t port, uint8_t *data, uint32_t size);

/* What the synth needs core 0 for: to write a program to the flash after a Save or a Clear. Gives 0
   at once when there is nothing to do, and 1 after a write, which takes about 50-100 ms, with the
   interrupts of core 0 off. The synth plays on meanwhile, but takes no MIDI from the Save until it is
   written, so call it often: every ms or so, from core 0 only. */
int spms1_task(void);

/* For a program that writes the flash itself (a file system, say), on core 0: before each erase or write, and
   after it. In between, the synth plays on, and the MIDI waits. The first waits for the synth to be ready for it, a
   buffer or two (about 3 ms). A write without them is only safe with the synth stopped by rp2040.idleOtherCore, as the
   EEPROM library of Arduino-Pico does. On the device only. */
void spms1_flash_begin(void);
void spms1_flash_end(void);

typedef struct {
  uint32_t min_us;            /* the time to make a buffer, with the MIDI, since the last call: */
  uint32_t max_us;            /*   what budget_us is for */
  uint32_t budget_us;
  uint32_t underruns;         /* since the start */
  uint32_t midi_waiting_max;  /* the most bytes waiting on a port, since the last call */
  uint32_t system_clock_khz;
  int32_t gc_roots;
  const char *raise_class;    /* a Ruby exception, which stopped the synth, or NULL */
  const char *raise_message;
} spms1_status_t;

void spms1_get_status(spms1_status_t *status);

#ifdef __cplusplus
}
#endif

#endif /* SPMS1_SYNTH_H */
