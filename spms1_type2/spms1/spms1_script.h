/*
 * MIDI Synthesizer SPMS-1 (type-2): what a script of the user, in Ruby on mruby/c, has beside class SPMS1 (a trial):
 * the hardware of the board, by GPIO, ADC, PWM and I2C, named after those of PicoRuby. The classes are in Ruby,
 * "spms1_script.rb", compiled with the script; here is what they call.
 */
#ifndef SPMS1_SCRIPT_H
#define SPMS1_SCRIPT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* What the board has beside the hardware: a flag of the VM set every 2 ms, so that a script that calls sleep_ms seldom, or
   never, gives way to the MIDI; and the last line that the script printed */
void spms1_script_port_init(volatile int8_t *flag_preemption);
extern volatile int8_t g_spms1_script_gave_way;
const char *spms1_script_last_line(void);

/* MIDI In for the script: from MIDIIn.new on, the host hands it the MIDI, and the script passes it on to the synth (until
   it ends). What the patch and the synth itself are set by still goes straight to the synth: SysEx, NRPN and RPN (CC 6,
   98 to 101), and the Channel Mode messages (CC 120 up). */
extern volatile int8_t g_spms1_script_midi_open;
int spms1_script_midi_push(int status, int data_1, int data_2);  /* a whole message, data_2: -1 for none; 0 if there is no room */
void spms1_script_midi_write(uint8_t port, uint8_t byte);         /* the bytes of an input, sorted as above */
int spms1_script_midi_has_room(void);

/* The port: SPMS-1 Web has the hardware on the screen. Below 0 is an error. */
int spms1_script_gpio_init(int pin, int flags);  /* the flags of GPIO of PicoRuby */
int spms1_script_gpio_read(int pin);
int spms1_script_gpio_write(int pin, int value);
int spms1_script_adc_init(int pin);
int spms1_script_adc_read(int pin);              /* 0 to 4095 */
int spms1_script_pwm_set(int pin, int frequency, int duty);  /* in Hz, and in 0.01% */
int spms1_script_i2c_init(int unit, int frequency, int sda_pin, int scl_pin);  /* a pin: -1 for the usual one */
int spms1_script_i2c_write(int unit, int address, const uint8_t *data, int size, int timeout_ms);
int spms1_script_i2c_read(int unit, int address, uint8_t *data, int size, int timeout_ms);

#ifdef __cplusplus
}
#endif

#endif /* SPMS1_SCRIPT_H */
