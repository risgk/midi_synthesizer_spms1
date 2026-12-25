/*
 * MIDI Synthesizer SPMS-1 (type-2) Web: the C API for the AudioWorkletProcessor
 * (spms1_web_synth_processor.js)
 *
 * Runs spms1_main.c, the Spinel output the sketch runs, as WebAssembly. This file stands in for
 * spms1.ino: the MIDI tables are the sketch's, and so are the MIDI handlers in Ruby
 * (spms1_control.rb), which the synth runs here, compiled by Spinel with it, at the start of each
 * buffer, where the sketch has mruby/c run them on core 0; write_to_audio_buffer hands the samples
 * to the AudioWorkletProcessor.
 *
 * spms1_web_run never returns: after Spms1_main sets the synth up, it calls sp_Spms1_s_process_buffer
 * a buffer at a time, which writes each sample out and, on the device, blocks while the output is
 * full. Here the build runs Binaryen's Asyncify on the WebAssembly, so that spms1_web_yield,
 * imported from the AudioWorkletProcessor, can unwind it out to it once a block is filled, and
 * rewind it back to the same place for the next block. (A block of the AudioWorkletProcessor is
 * not a buffer of the synth, so Asyncify stays.)
 */
#include <stdint.h>

#include <emscripten/emscripten.h>



/* ---- MIDI state, the sketch's own ---- */

/* The MIDI comes while Spms1_main is unwound (see spms1_web_yield), in the middle of a call to
   Spinel's code, which cannot take another: the bytes are kept, for the handlers in Ruby to take
   at the start of the next buffer (Host.receive_midi_byte, spms1_midi_state.h). */
#include "spms1_synth_host.h"

/* The editor sends several messages in one send() (an NRPN is three CCs), so the bytes are parsed
   as a stream, when the handlers take them. */
EMSCRIPTEN_KEEPALIVE void spms1_web_midi_byte(int byte) {
  uint8_t b = (uint8_t)byte;
  spms1_midi_write(SPMS1_MIDI_PORT_USB, &b, 1);
}

/* ---- The sequencer in Ruby (spms1_sequencer.rb), which mruby/c runs: one more MIDI input ---- */

#include "spms1_sequencer.h"

static int g_sequencer_on;
static uint32_t g_sequencer_frames;  /* its clock, which stops while it is off */

/* Turned off, it stops where it is, with the note it left on let go; turned on again, it goes on. */
EMSCRIPTEN_KEEPALIVE void spms1_web_sequencer(int on) {
  if (on) {
    spms1_sequencer_init();  /* the first time only */
  } else if (g_sequencer_on) {
    spms1_sequencer_release();
  }
  g_sequencer_on = on;
}

/* ---- Audio, the sketch's side of the ffi_func interface ---- */

#define SPMS1_WEB_MAX_BLOCK_SIZE (1024)

static uint32_t g_sample_rate = 48000;
static uint32_t g_audio_buffers = 2;
static uint32_t g_audio_buffer_words = 64;

static float g_left[SPMS1_WEB_MAX_BLOCK_SIZE];
static float g_right[SPMS1_WEB_MAX_BLOCK_SIZE];
static int g_block_size = 128;
static int g_block_frames;

void set_sample_rate(int32_t v) { g_sample_rate = (uint32_t)v; }
int32_t get_sample_rate(void) { return (int32_t)g_sample_rate; }
void set_audio_buffers(int32_t v) { g_audio_buffers = (uint32_t)v; }
int32_t get_audio_buffers(void) { return (int32_t)g_audio_buffers; }
void set_audio_buffer_words(int32_t v) { g_audio_buffer_words = (uint32_t)v; }
int32_t get_audio_buffer_words(void) { return (int32_t)g_audio_buffer_words; }

void start_audio(void) {}
void stop_audio(void) {}
void start_debug_measure(void) {}
void stop_debug_measure(void) {}

/* Imported from the AudioWorkletProcessor, which unwinds Spms1_main here (Asyncify) and rewinds
   it back for the next block. */
__attribute__((import_module("env"), import_name("spms1_web_yield"))) void spms1_web_yield(void);

/* Returns once the block is full, as the I2S driver returns once the output has room. */
void write_to_audio_buffer(float l, float r) {
  g_left[g_block_frames] = l;
  g_right[g_block_frames] = r;
  if (++g_block_frames >= g_block_size) {
    spms1_web_yield();
  }
}

/* ---- The C API ---- */

/* The data of Asyncify: the start and the end of the buffer that keeps the unwound call stack
   (Spms1_main and write_to_audio_buffer), followed by the buffer itself. */
#define SPMS1_WEB_ASYNCIFY_STACK_SIZE (64 * 1024)

static struct {
  uint32_t start;
  uint32_t end;
  uint8_t stack[SPMS1_WEB_ASYNCIFY_STACK_SIZE];
} g_asyncify_data;

EMSCRIPTEN_KEEPALIVE int spms1_web_max_block_size(void) { return SPMS1_WEB_MAX_BLOCK_SIZE; }
EMSCRIPTEN_KEEPALIVE float *spms1_web_left(void) { return g_left; }
EMSCRIPTEN_KEEPALIVE float *spms1_web_right(void) { return g_right; }
EMSCRIPTEN_KEEPALIVE int spms1_web_sample_rate(void) { return (int)g_sample_rate; }

/* Resets the buffer of Asyncify, before it unwinds Spms1_main. */
EMSCRIPTEN_KEEPALIVE void *spms1_web_asyncify_data(void) {
  g_asyncify_data.start = (uint32_t)(uintptr_t)g_asyncify_data.stack;
  g_asyncify_data.end = (uint32_t)(uintptr_t)(g_asyncify_data.stack + SPMS1_WEB_ASYNCIFY_STACK_SIZE);
  return &g_asyncify_data;
}

/* Sets how many frames (1 to spms1_web_max_block_size()) the next spms1_web_run() renders to
   spms1_web_left() and spms1_web_right(). */
EMSCRIPTEN_KEEPALIVE void spms1_web_begin_block(int numFrames) {
  if (numFrames < 1) numFrames = 1;
  if (numFrames > SPMS1_WEB_MAX_BLOCK_SIZE) numFrames = SPMS1_WEB_MAX_BLOCK_SIZE;
  g_block_size = numFrames;
  g_block_frames = 0;
}

/* Starts the synth the first time, and is called again to rewind it after that. */
EMSCRIPTEN_KEEPALIVE void spms1_web_run(void) {
  Spms1_main();
  for (;;) {
    if (g_sequencer_on) {
      spms1_sequencer_run((uint32_t)((uint64_t)g_sequencer_frames * 1000000 / g_sample_rate));
      g_sequencer_frames += g_audio_buffer_words;
    }
    /* Called directly, not through spms1_process_buffer as the sketch does: Spms1_main_try calls
       the entry through a pointer, which Asyncify, built with asyncify-ignore-indirect
       (spms1_web_build.js), cannot unwind through. It would give nothing here anyway: setjmp takes
       the path of no exception, and a raise traps (spms1_web_compat.h). */
    sp_Spms1_s_process_buffer();
  }
}
