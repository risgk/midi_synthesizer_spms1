/* Force-included (-include) ahead of every Spinel translation unit in the PC build, so that the
   vendored runtime, as the sketch has it, compiles unmodified on the computer. What Windows lacks
   of POSIX, Spinel's own Windows port (sim_spinel/win32) gives. */
#ifndef SPMS1_HOST_COMPAT_H
#define SPMS1_HOST_COMPAT_H
/* As sp_cold.c asks for itself (statx, dladdr), ahead of the headers below, which would fix the
   feature-test macros before it. */
#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif

#include <math.h>
#include <stdlib.h>
#include <signal.h>
/* stddef.h spells out long double in max_align_t, so it has to be in before sp_array.c defines
   double as float. */
#include <stddef.h>
#include <stdint.h>
#if defined(__APPLE__)
/* So does xlocale.h on macOS, which sp_core.c includes after it. */
#include <xlocale.h>
#endif

/* The same define turns the long double inside the host libc's type-generic math macros into
   long float wherever they are used. */
#undef isnan
#undef isinf
#undef isfinite
#undef signbit
#undef fpclassify
#define isnan(x)      __builtin_isnan(x)
#define isinf(x)      __builtin_isinf(x)
#define isfinite(x)   __builtin_isfinite(x)
#define signbit(x)    __builtin_signbit(x)
#define fpclassify(x) __builtin_fpclassify(FP_NAN, FP_INFINITE, FP_NORMAL, FP_SUBNORMAL, FP_ZERO, x)

#if defined(__APPLE__)
/* Mach-O wants "segment,section", so the .time_critical of the #define main in
   spinel_rt_mcu_head.h is not a valid section name there. Nothing else in the runtime spells section(. */
#define section(x) used
#endif

#endif
