/* The sequencer in Ruby (spms1_sequencer.rb) that mruby/c runs beside the synth (spms1_sequencer.c) */
#ifndef SPMS1_SEQUENCER_H
#define SPMS1_SEQUENCER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Loads the script. write takes a whole MIDI message (or more) for the synth, and gives 1, or 0 for
   one not taken. */
void spms1_sequencer_init(int (*write)(const uint8_t *data, uint32_t size));

/* Runs the script until it sleeps past now_us, a clock in microseconds that may wrap; called over
   and over by one thread, once a buffer for one. */
void spms1_sequencer_run(uint32_t now_us);

/* 0; 1 once the script has ended; 2 an exception, 3 an abort, 4 the bytecode not loaded */
extern volatile int32_t g_spms1_sequencer_stopped;

#ifdef __cplusplus
}
#endif

#endif /* SPMS1_SEQUENCER_H */
