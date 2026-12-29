/*
 * MIDI Synthesizer SPMS-1 (type-2): what a script of the user, in Ruby, has beside class SPMS1:
 * the hardware of the board, by GPIO, ADC, PWM and I2C, named after those of PicoRuby. The classes are in Ruby,
 * "spms1_script.rb", compiled with the script; here is what they call.
 */
#ifndef SPMS1_SCRIPT_H
#define SPMS1_SCRIPT_H

#include <stdint.h>

#include "spms1_synth.h"

#ifdef __cplusplus
extern "C" {
#endif

/* What the board has beside the hardware: a flag of the VM set every 2 ms, so that a script that calls sleep_ms seldom, or
   never, gives way to the MIDI; and the last line that the script printed */
void spms1_script_port_init(volatile int8_t *flag_preemption);
int spms1_script_port_crashed(void);  /* whether the device has just started again as it crashed while a script ran; once only */
void spms1_script_port_reset(void);  /* no flag any more, and the pins let go */
extern volatile int8_t g_spms1_script_gave_way;
extern volatile uint16_t g_spms1_script_in_vm;  /* set to 1 at each run of the VM, and to 0 after it: a run that is too long is stuck */
void spms1_script_call_on_vm_stack(void (*function)(uint32_t), uint32_t value);  /* on the board, for mruby */
int spms1_script_print(const char *text, int size);
const char *spms1_script_last_line(void);
void spms1_script_clear_line(void);

/* MIDI In for the script: from SPMS1::MIDIIn.new on, the host hands it the MIDI, and the script passes it on to the synth (until
   it ends). What the patch and the synth itself are set by still goes straight to the synth: SysEx, NRPN and RPN (CC 6,
   98 to 101), and the Channel Mode messages (CC 120 up). Of the System Real-Time messages, it has Clock, Start, Continue and Stop. */
extern volatile int8_t g_spms1_script_midi_open;
int spms1_script_midi_push(int status, int data_1, int data_2);  /* a whole message, data_1: 255 and data_2: -1 for none; 0 if there is no room */
void spms1_script_midi_write(uint8_t port, uint8_t byte);         /* the bytes of an input, sorted as above */
int spms1_script_midi_has_room(uint8_t port);

/* UART MIDI for the script: while a script runs, it is SPMS1::MIDIIn.new or UART.new that starts it, on the pins that they tell, or on those of
   the sketch (-1); without a script, spms1_script_ports_run does, on those of the sketch.
   From UART.new on, its bytes go to the script alone, as they are, and those that the script writes go to its output, which the sketch
   takes from _out. The speed is that of MIDI, but for a script that tells another one:
   it is kept once the script has ended too. _begin (speed: 0 for the one that it has) gives 0; 1 if the sketch has no UART MIDI; or -1 if a pin is not free. */
#define SPMS1_SCRIPT_UART_SPEED (31250)
#define SPMS1_SCRIPT_UART_SPEED_MIN (1200)
#define SPMS1_SCRIPT_UART_SPEED_MAX (115200)
#define SPMS1_SCRIPT_UART_SIZE (256)  /* a power of 2 */
extern volatile int8_t g_spms1_script_uart_open;
void spms1_script_uart_midi(int tx_pin, int rx_pin, void (*set)(int tx_pin, int rx_pin, int speed));  /* set starts it, or with -1 ends it */
int spms1_script_uart_begin(int tx_pin, int rx_pin, int speed);
int spms1_script_uart_out(void);  /* a byte, or -1 */
void spms1_script_midi_hold(void);    /* as the script starts: Note On does not go to the synth until SPMS1::MIDIIn.new or UART.new */
void spms1_script_midi_let_go(void);  /* as the script ends */

/* The audio output, which SPMS1.new of a script chooses: audio is 1 for PWM audio, 0 for I2S, and -1 for that of the sketch, which
   _default tells. _audio starts the synth with it, or changes that of the synth: 0 if a pin is not free. While a script
   is kept, only SPMS1.new starts the synth, so without it there is no sound; without a script, spms1_script_ports_run does. */
void spms1_script_audio_default(const spms1_config_t *config);
int spms1_script_audio(int data_pin, int bclk_pin, int mute_off_pin, int pwm_l_pin, int pwm_r_pin, int audio);
void spms1_script_ports_run(void);   /* called over and over */
void spms1_script_ports_none(void);  /* there is no script: the audio and UART MIDI of the sketch again */

/* A script sent over MIDI (spms1_script_loader.c), on the device only. The version goes up with what the scripts can call: a
   script that needs a later one is refused. The bytes of an input go to _write, and what is to be sent back comes from _read, a
   whole message; _run does what takes time, and gives 0 when there is nothing to wait for before the script is run. */
#define SPMS1_SCRIPT_VERSION (2)
void spms1_script_loader_write(uint8_t port, uint8_t byte);
uint32_t spms1_script_loader_read(uint8_t port, uint8_t *data, uint32_t size);
int spms1_script_loader_run(uint32_t now_us);
const uint8_t *spms1_script_kept(void);  /* its bytecode, in the flash, or NULL */

/* Where it is kept: below the programs that Save keeps. NULL if the program of the device reaches it. A write is of a page
   of 256 bytes, and the bytecode after it, in RAM up to the end of its last page; page NULL only erases. */
#define SPMS1_SCRIPT_FLASH_SIZE (32 * 1024)
const uint8_t *spms1_script_flash(void);
void spms1_script_flash_write(const uint8_t *page, const uint8_t *data, uint32_t size);

/* The port: SPMS-1 Web has the hardware on the screen. Below 0 is an error. */
uint64_t spms1_script_time_us(void);  /* since the start */
int spms1_script_gpio_init(int pin, int flags);  /* the flags of GPIO of PicoRuby */
int spms1_script_gpio_read(int pin);
int spms1_script_gpio_write(int pin, int value);
int spms1_script_adc_init(int pin);
int spms1_script_adc_read(int pin);              /* 0 to 4095 */
int spms1_script_pwm_set(int pin, int frequency, int duty);  /* in Hz, and in 0.01% */
int spms1_script_i2c_init(int unit, int frequency, int sda_pin, int scl_pin);  /* a pin: -1 for the usual one */
int spms1_script_i2c_write(int unit, int address, const uint8_t *data, int size, int timeout_ms, int nostop);
int spms1_script_i2c_read(int unit, int address, uint8_t *data, int size, int timeout_ms);

#ifdef __cplusplus
}
#endif

#endif /* SPMS1_SCRIPT_H */
