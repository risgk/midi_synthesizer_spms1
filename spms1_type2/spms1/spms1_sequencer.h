/* The sequencer in Ruby (spms1_sequencer.rb) that mruby/c runs beside the synth (spms1_sequencer.c) */
#ifndef SPMS1_SEQUENCER_H
#define SPMS1_SEQUENCER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Loads the script, which writes its MIDI to the synth itself (spms1_synth.h). */
void spms1_sequencer_init(void);

/* Runs the script until it sleeps past now_us, a clock in microseconds that may wrap; called over
   and over by one thread, once a buffer for one. */
void spms1_sequencer_run(uint32_t now_us);

/* Lets go the note that its last message left on, for a host that stops calling spms1_sequencer_run. */
void spms1_sequencer_release(void);

/* 0; 1 once the script has ended; 2 an exception, 3 an abort, 4 the bytecode not loaded */
extern volatile int32_t g_spms1_sequencer_stopped;

#ifdef __cplusplus
}
#endif

#endif /* SPMS1_SEQUENCER_H */
