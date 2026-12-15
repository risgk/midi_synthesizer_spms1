/* For the MCU, at the end of spinel_rt.h: what binds the generated code to the runtime. Kept out of
   spinel_rt.h for the same reason as spinel_rt_mcu_head.h. */
#ifndef SPINEL_RT_MCU_COLD_H
#define SPINEL_RT_MCU_COLD_H

/* sp_types.h declares sp_float as float for the MCU (see spinel_mcu/spinel_mcu.patch). This stops the build
   if a new release declares it in a way the patch no longer reaches. */
_Static_assert(!SPINEL_FLOAT32 || sizeof(sp_float) == sizeof(float), "sp_float must be float for the MCU");

/* What follows spinel_rt.h is the generated code, which spells double itself where it means
   Float: in casts and temporaries ((double)(n), double _t1 = x for Float#floor) and in the Float
   constants (DBL_EPSILON for Float::EPSILON). The runtime above is written in sp_float, and these
   bind the generated code to it. They are all that is left of float for double, and they are
   for the generated code only: a Spinel that spelled sp_float and SP_FLOAT_EPSILON there would
   need none of them (see spinel_mcu/UPSTREAM_PROPOSAL_DRAFT.md). */
#if SPINEL_FLOAT32
#define double float
#undef DBL_DIG
#define DBL_DIG FLT_DIG
#undef DBL_EPSILON
#define DBL_EPSILON FLT_EPSILON
#undef DBL_MANT_DIG
#define DBL_MANT_DIG FLT_MANT_DIG
#undef DBL_MAX
#define DBL_MAX FLT_MAX
#undef DBL_MAX_EXP
#define DBL_MAX_EXP FLT_MAX_EXP
#undef DBL_MIN
#define DBL_MIN FLT_MIN
#undef DBL_MIN_EXP
#define DBL_MIN_EXP FLT_MIN_EXP
#endif

#if SPINEL_BARE_METAL
/* No fault handler to arm for the stack (sp_fiber.c is left out with SPINEL_BARE_METAL). */
#define sp_stack_guard_init() ((void)0)
/* No signal ever arrives, so the poll Spinel puts at the back edge of every loop, a load of this
   volatile flag and a branch, reads a constant 0 and goes. It is the generated code's only use of
   SP_ATOMIC_LOAD, and with nothing running beside it a plain read is all one could be. */
static const int sp_sig_pending_flag_mcu = 0;
#define sp_sig_pending_flag sp_sig_pending_flag_mcu
#undef SP_ATOMIC_LOAD
#define SP_ATOMIC_LOAD(p, mo) (*(p))
#endif

/* The sketch's own functions that are to inline into the generated code, ahead of its extern
   declarations of them. */
#include "spms1_bus.h"
#include "spms1_dsp.h"
#include "spms1_midi_read.h"
/* The generated code's per-buffer parameter function, declared to stay out of the buffer's own. */
#include "spms1_parameters.h"

/* Puts the synth core in RAM: Spms1.process_buffer (spms1_main.rb), the function the host calls a
   buffer, which Spinel writes with --ext-entry. Its declaration here, ahead of Spinel's own, gives it
   the attributes, as GCC merges them. flatten pulls the module process methods into it. Without it
   GCC stops inlining them once a module type has two instances and so two call sites, and anything
   not inlined into it runs from XIP flash, it being the only function that carries .time_critical.
   Spms1_main, the top level that sets the synth up (--ext-init), runs once and stays in flash. */
sp_int sp_Spms1_s_process_buffer(void) __attribute__((section(".time_critical"), flatten));
/* The wrapper the host makes each buffer's call through (spms1_run.h), in RAM as well: its setjmp
   (in the C library, from flash) is the one thing a buffer costs more for it. */
int Spms1_main_try(void (*fn)(void *), void *ctx, const char **cls, const char **msg)
  __attribute__((section(".time_critical")));

#endif /* SPINEL_RT_MCU_COLD_H */
