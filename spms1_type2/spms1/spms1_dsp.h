/* Arithmetic for Dsp (spms1_dsp.rb) that Ruby has no single operation for: the larger and the
   smaller of two Floats, each one instruction on the device (vmaxnm.f32 and vminnm.f32, FPv5), for
   the clamps that otherwise take a subtraction, an abs and an addition a side. Neither is NaN in
   the synth; for any other pair they are what a comparison would pick. Included, as spms1_bus.h is,
   ahead of spms1_main.c's extern declarations of them. */
#ifndef SPMS1_DSP_H
#define SPMS1_DSP_H

#include <stdint.h>

static inline float float_max(float a, float b) {
  return __builtin_fmaxf(a, b);
}

static inline float float_min(float a, float b) {
  return __builtin_fminf(a, b);
}

/* The delay line of the chorus (spms1_chorus.rb, of which the synth has one), as a plain C array, as
   the signal bus is (spms1_bus.h): a read or a write is one load or store, where an Array of Spinel's
   checks the index and the element at every access; the chorus reads four samples a tap for its
   cubic interpolation, which with an Array was about 50 us more a buffer. The interpolation itself is
   in spms1_chorus.rb. SPMS1_CHORUS_LINE_SIZE is DELAY_LINE_SIZE there; every index is masked to it. */
#define SPMS1_CHORUS_LINE_SIZE 512

static float spms1_chorus_line[SPMS1_CHORUS_LINE_SIZE];

static inline float get_chorus_line(int32_t index) {
  return spms1_chorus_line[index & (SPMS1_CHORUS_LINE_SIZE - 1)];
}

static inline void set_chorus_line(int32_t index, float value) {
  spms1_chorus_line[index & (SPMS1_CHORUS_LINE_SIZE - 1)] = value;
}

/* The memory of the rest of what a sample reads and writes, the host's for the same reason: with these
   as Arrays, a buffer was about 120 us longer (estimated). Every size is a power of 2, and every index
   is masked to it, so none reaches outside; the first index is always a literal in the Ruby. */

/* The lookup tables, made in Ruby and copied here by Dsp.set_table:
    0 OSC_FREQ
    1 FILTER_G
    2 FILTER_K
    3 FILTER_RESONANCE_LEVEL
    4 FILTER_DRIVE
    5 AMP_DISTORTION_GAIN
    6 AMP_DISTORTION_COMP
    7 ENV_GEN_EXP
    8 LFO_FREQ
    9 CHORUS_FREQ
   10 PITCH_EXP */
#define SPMS1_TABLES 11
#define SPMS1_TABLE_SIZE 128

static float spms1_tables[SPMS1_TABLES][SPMS1_TABLE_SIZE];

static inline float get_table(int32_t number, int32_t index) {
  return spms1_tables[number][index & (SPMS1_TABLE_SIZE - 1)];
}

static inline void set_table(int32_t number, int32_t index, float value) {
  spms1_tables[number][index & (SPMS1_TABLE_SIZE - 1)] = value;
}

/* The limiter's look-ahead (spms1_amp.rb) */
#define SPMS1_LIMITER_LINE_SIZE 256

static float spms1_limiter_line[SPMS1_LIMITER_LINE_SIZE];

static inline float get_limiter_line(int32_t index) {
  return spms1_limiter_line[index & (SPMS1_LIMITER_LINE_SIZE - 1)];
}

static inline void set_limiter_line(int32_t index, float value) {
  spms1_limiter_line[index & (SPMS1_LIMITER_LINE_SIZE - 1)] = value;
}

/* The delay's lines, L and R (spms1_delay.rb), in 16 bits, half the RAM of floats: 64 KB for the two.
   Truncated toward 0, not rounded, so that the repeats die away to silence. On the device each way is an
   instruction or two (VCVT with 15 fraction bits, SSAT). The dry signal does not go through them. */
#define SPMS1_DELAY_LINE_SIZE 16384

static int16_t spms1_delay_line[2][SPMS1_DELAY_LINE_SIZE];

static inline float get_delay_line(int32_t channel, int32_t index) {
  return (float)spms1_delay_line[channel][index & (SPMS1_DELAY_LINE_SIZE - 1)] * (1.0f / 32768.0f);
}

static inline void set_delay_line(int32_t channel, int32_t index, float value) {
  int32_t fixed = (int32_t)(value * 32768.0f);
  fixed = (fixed > 32767) ? 32767 : ((fixed < -32768) ? -32768 : fixed);
  spms1_delay_line[channel][index & (SPMS1_DELAY_LINE_SIZE - 1)] = (int16_t)fixed;
}

/* The buffer being made, L and R (spms1_main.rb, AUDIO_BUFFER_WORDS the same) */
#define SPMS1_OUTPUT_SIZE 64

static float spms1_output[2][SPMS1_OUTPUT_SIZE];

static inline float get_output(int32_t channel, int32_t index) {
  return spms1_output[channel][index & (SPMS1_OUTPUT_SIZE - 1)];
}

static inline void set_output(int32_t channel, int32_t index, float value) {
  spms1_output[channel][index & (SPMS1_OUTPUT_SIZE - 1)] = value;
}

#endif /* SPMS1_DSP_H */
