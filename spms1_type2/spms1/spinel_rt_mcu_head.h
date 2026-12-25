/* MCU settings for the Spinel runtime: what spinel_rt.h needs before anything else.
   spinel_rt.h includes this at its top, ahead of every system header. It is kept out of
   spinel_rt.h so that what a new Spinel release has to take again stays small: spinel_rt.h
   carries only the #include line for it (see spinel_mcu/spinel_mcu.patch). */
#ifndef SPINEL_RT_MCU_HEAD_H
#define SPINEL_RT_MCU_HEAD_H

/* The synth core goes in RAM by the declaration of Spms1.process_buffer in spinel_rt_mcu_cold.h. */
/* Integer + - * as plain C, as `spinel --int-overflow=wrap` builds them, rather than with a check
   that raises on overflow. The synth's integers are indices and counters that stay far inside 32
   bits, and a raise on the MCU stops the sound as surely as a wrong index would, so the checks
   buy nothing there, and in the per-sample code they would be about 8% of all instructions. */
#define SP_INT_OVERFLOW_MODE_WRAP 1
#pragma GCC optimize ("O3")
#if defined(__arm__)
#pragma GCC target ("thumb")
#endif
#if defined(ARDUINO_ARCH_RP2040) || defined(PICO_ON_DEVICE)  /* Arduino-Pico, or the Pico SDK alone */
/* memset in RAM (spms1_synth.cpp), for the calls GCC writes by itself as well, which clear the GC root
   frames of the synth core every buffer: the C library's is in flash. The core is to run from RAM alone,
   so that it does not wait for the flash. Declared ahead of string.h, which the name then holds for. */
#include <stddef.h>
extern void *memset(void *, int, size_t) __asm__("spms1_ram_memset");
#endif
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wunused-function"

#endif /* SPINEL_RT_MCU_HEAD_H */
