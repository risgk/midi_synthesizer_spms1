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

#endif /* SPMS1_DSP_H */
