/*
 * MIDI Synthesizer SPMS-1 (type-2): the sequencer in C, the phrase of spms1_sequencer.rb (a trial)
 */
#include "spms1_sequencer.h"

#if SPMS1_TEST_SEQUENCER_VM == SPMS1_TEST_SEQUENCER_VM_NONE

#include "spms1_synth.h"

#define MIDI_CHANNEL (1)
#define STEP_MS      (250)  /* the 8th note at 120 BPM */
#define GATE_MS      (125)
static const uint8_t NOTES[] = {60, 64, 67, 72};  /* C4, E4, G4, C5 */

volatile int32_t g_spms1_sequencer_stopped = 0;

static int s_initialized = 0;
static int s_started = 0;
static uint32_t s_wake_us = 0;
static uint32_t s_step = 0;
static int s_note_on = 0;

static void write_note(int on, uint8_t velocity) {
  uint8_t message[3] = {(uint8_t)((on ? 0x90 : 0x80) + MIDI_CHANNEL - 1), NOTES[s_step], velocity};
  spms1_midi_write(SPMS1_MIDI_PORT_SEQUENCER, message, 3);
  s_note_on = on;
}

void spms1_sequencer_init(void) {
  if (s_initialized) {
    return;
  }
  spms1_config_t config = SPMS1_CONFIG_DEFAULT;
  if (!spms1_start(&config)) {
    g_spms1_sequencer_stopped = 2;
  }
  s_initialized = 1;
}

/* The times add up from one to the next, not from when this is called, so that the tempo does not drift. */
void spms1_sequencer_run(uint32_t now_us) {
  if (!s_initialized || g_spms1_sequencer_stopped) {
    return;
  }
  if (!s_started) {
    s_started = 1;
    s_wake_us = now_us;
  }
  while ((int32_t)(now_us - s_wake_us) >= 0) {
    if (!s_note_on) {
      write_note(1, 100);
      s_wake_us += GATE_MS * 1000;
    } else {
      write_note(0, 64);
      s_step = (s_step + 1) % sizeof(NOTES);
      s_wake_us += (STEP_MS - GATE_MS) * 1000;
    }
  }
}

void spms1_sequencer_release(void) {
  if (s_note_on) {
    uint8_t message[3] = {(uint8_t)(0x80 + MIDI_CHANNEL - 1), NOTES[s_step], 64};
    spms1_midi_write(SPMS1_MIDI_PORT_SEQUENCER, message, 3);
  }
}

#endif  /* SPMS1_TEST_SEQUENCER_VM == SPMS1_TEST_SEQUENCER_VM_NONE */
