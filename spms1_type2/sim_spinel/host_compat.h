/* Force-included (-include) ahead of every Spinel translation unit in the PC build, so that the
   vendored runtime, trimmed for the microcontrollers, compiles unmodified on Windows and macOS. */
#ifndef SPMS1_HOST_COMPAT_H
#define SPMS1_HOST_COMPAT_H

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

#if defined(_WIN32)
static inline int setenv(const char *k, const char *v, int overwrite) {
  (void)overwrite;
  return _putenv_s(k, v);
}
static inline int unsetenv(const char *k) { return _putenv_s(k, ""); }
#define malloc_trim(x) ((void)0)

/* MinGW has no POSIX locale_t. sp_core.c pins the "C" locale with it around snprintf, and the
   simulator never leaves the "C" locale, so these do nothing. */
#include <locale.h>
typedef int locale_t;
#define LC_ALL_MASK 0
static inline locale_t newlocale(int mask, const char *name, locale_t base) {
  (void)mask; (void)name; (void)base;
  return 1;
}
static inline locale_t uselocale(locale_t loc) { (void)loc; return 0; }

/* MinGW's stdio has its own names for the stream lock, which the runtime takes around a puts, and
   putc does the same as putc_unlocked under it. */
#include <stdio.h>
#define flockfile(f) _lock_file(f)
#define funlockfile(f) _unlock_file(f)
#define putc_unlocked(c, f) putc(c, f)

/* MinGW has the _s forms of these, with the arguments the other way round. Taken under names of
   their own, so that a MinGW whose headers have the _r ones too is no different. */
#include <time.h>
static inline struct tm *sp_win_localtime_r(const time_t *t, struct tm *tm) { return localtime_s(tm, t) ? NULL : tm; }
static inline struct tm *sp_win_gmtime_r(const time_t *t, struct tm *tm) { return gmtime_s(tm, t) ? NULL : tm; }
#define localtime_r sp_win_localtime_r
#define gmtime_r sp_win_gmtime_r

/* MinGW has no memmem (a GNU one, which Spinel's String#index and #scan take). A plain search under a
   name of its own, as above. */
#include <string.h>
static inline void *sp_win_memmem(const void *h, size_t hn, const void *n, size_t nn) {
  if (nn == 0) return (void *)h;
  for (const char *p = (const char *)h; hn >= nn; p++, hn--)
    if (*p == *(const char *)n && memcmp(p, n, nn) == 0) return (void *)p;
  return NULL;
}
#define memmem sp_win_memmem

/* Random seeds for the runtime's Random and SecureRandom, which the simulator does not use. */
#include <stdlib.h>
static inline int sp_win_getentropy(void *buf, size_t n) {
  for (size_t i = 0; i < n; i++) ((unsigned char *)buf)[i] = (unsigned char)rand();
  return 0;
}
#define getentropy sp_win_getentropy

/* Only the runtime's Errno table names these, with Linux's numbers; Windows has neither. */
#ifndef ESTALE
#define ESTALE 116
#endif
#ifndef EDQUOT
#define EDQUOT 122
#endif

/* Only the runtime's Signal.list table names these; Windows defines six signals. */
#ifndef SIGHUP
#define SIGHUP    1
#define SIGQUIT   3
#define SIGTRAP   5
#define SIGBUS    7
#define SIGKILL   9
#define SIGUSR1   10
#define SIGUSR2   12
#define SIGPIPE   13
#define SIGALRM   14
#define SIGCHLD   17
#define SIGCONT   18
#define SIGSTOP   19
#define SIGTSTP   20
#define SIGTTIN   21
#define SIGTTOU   22
#define SIGURG    23
#define SIGXCPU   24
#define SIGXFSZ   25
#define SIGVTALRM 26
#define SIGPROF   27
#define SIGWINCH  28
#define SIGIO     29
#define SIGSYS    31
#endif
#endif

#endif
