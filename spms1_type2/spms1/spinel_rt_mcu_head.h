/* MCU settings for the Spinel runtime: what spinel_rt.h needs before anything else.
   spinel_rt.h includes this at its top, ahead of every system header. It is kept out of
   spinel_rt.h so that what a new Spinel release has to take again stays small: spinel_rt.h
   carries only the #include line for it (see spinel_mcu/spinel_mcu.patch). */
#ifndef SPINEL_RT_MCU_HEAD_H
#define SPINEL_RT_MCU_HEAD_H

/* The synth core goes in RAM by the declaration of Spms1.process_buffer in spinel_rt_mcu_cold.h. */
/* Float literals of the generated code as float where Float is float (SPINEL_FLOAT32 in sp_types.h,
   1 unless defined otherwise), as a Spinel that spelled them SP_FLT(0.5) would not need. */
#if !defined(SPINEL_FLOAT32) || SPINEL_FLOAT32
#pragma GCC optimize("single-precision-constant")
#endif
/* Integer + - * as plain C, as `spinel --int-overflow=wrap` builds them, rather than with a check
   that raises on overflow. The synth's integers are indices and counters that stay far inside 32
   bits, and a raise on the MCU stops the sound as surely as a wrong index would, so the checks
   buy nothing there, and in the per-sample code they would be about 8% of all instructions. */
#define SP_INT_OVERFLOW_MODE_WRAP 1
#pragma GCC optimize ("O3")
#if defined(__arm__)
#pragma GCC target ("thumb")
#endif
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wunused-function"

#endif /* SPINEL_RT_MCU_HEAD_H */
