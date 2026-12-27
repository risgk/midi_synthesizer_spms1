/*
 * MIDI Synthesizer SPMS-1 (type-2): the API of the synth (spms1_synth.h) for the simulators and SPMS-1
 * Web, which run it by themselves, in place of core 1 (Spms1_main and spms1_process_buffer)
 *
 * Included once per program: the MIDI state and the queues, and what stands in for the rest.
 */
#ifndef SPMS1_SYNTH_HOST_H
#define SPMS1_SYNTH_HOST_H

#define SPMS1_MIDI_QUEUE
#define SPMS1_MIDI_QUEUE_SIZE (65536)  /* a patch is written at once */
#include "spms1_midi_state.h"
#include "spms1_run.h"

/* The synth runs already, or is about to. */
int spms1_start(const spms1_config_t *config) {
  (void)config;
  return 1;
}

uint32_t spms1_midi_read(uint8_t port, uint8_t *data, uint32_t size) {
  (void)port;
  (void)data;
  (void)size;
  return 0;
}

/* A Save is written at once. */
int spms1_task(void) {
  return 0;
}

/* The MIDI waiting only: the hosts measure the time themselves, if they do. */
void spms1_get_status(spms1_status_t *status) {
  spms1_status_t s = {0};
  s.midi_waiting_max = g_spms1_midi_queue_max;
  g_spms1_midi_queue_max = 0;
  *status = s;
}

#endif /* SPMS1_SYNTH_HOST_H */
