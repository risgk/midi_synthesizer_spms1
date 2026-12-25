/* For the MCU, at the end of spinel_rt.h: what binds the generated code to the runtime. Kept out of
   spinel_rt.h for the same reason as spinel_rt_mcu_head.h. */
#ifndef SPINEL_RT_MCU_COLD_H
#define SPINEL_RT_MCU_COLD_H

/* sp_types.h declares sp_float as float for the MCU (see spinel_mcu/spinel_mcu.patch). This stops the build
   if a new release declares it in a way the patch no longer reaches. */
_Static_assert(!SP_USE_FLOAT32 || sizeof(sp_float) == sizeof(float), "sp_float must be float for the MCU");

/* No signal ever arrives, so the poll Spinel puts at the back edge of every loop, a load of this
   volatile flag and a branch, reads a constant 0 and goes. It is the generated code's only use of
   SP_ATOMIC_LOAD, and with nothing running beside it a plain read is all one could be. Spinel also
   sets the flag to ask the next safe point for a collection an allocation could not run
   (sp_gc_alloc_nogc: a Bignum operation, an FFI Array copy, some String temporaries); the synth
   makes none of them, and allocates nothing per buffer, so no such collection is left waiting. */
static const int sp_sig_pending_flag_mcu = 0;
#define sp_sig_pending_flag sp_sig_pending_flag_mcu
#undef SP_ATOMIC_LOAD
#define SP_ATOMIC_LOAD(p, mo) (*(p))

/* The slot of a GC root frame that holds a copy of a temporary: as sp_gc.h defines it, but set a member
   at a time. A compound literal makes GCC keep a template of it in the constants, which are in flash,
   and the synth core is to read nothing from there (see spms1_ram_memset in spinel_rt_mcu_head.h). */
static inline __attribute__((always_inline)) sp_RbVal sp_gc_slot_ptr_mcu(void *p) {
  sp_RbVal r;
  r.tag = SP_TAG_OBJ;
  r.cls_id = SP_BUILTIN_OBJECT;
  r.v.p = p;
  return r;
}
#undef SP_GC_SLOT_PTR
#define SP_GC_SLOT_PTR(ptr) sp_gc_slot_ptr_mcu((void *)(ptr))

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
/* The wrapper the host makes the calls through (spms1_run.h), in RAM as well, but for its setjmp, which is
   the C library's, in flash: the sketch enters it once, for all of its buffers. */
int Spms1_main_try(void (*fn)(void *), void *ctx, const char **cls, const char **msg)
  __attribute__((section(".time_critical")));

#endif /* SPINEL_RT_MCU_COLD_H */
