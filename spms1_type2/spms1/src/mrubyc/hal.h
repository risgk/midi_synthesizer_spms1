/*
 * SPMS-1: the hardware abstraction layer mruby/c asks for (after its hal/minimal.h), for the one
 * VM that spms1_sequencer_mrubyc.c runs, without the scheduler: no timer, no interrupts to mask, and no
 * console, so p and puts print nothing. An abort ends up in spms1_sequencer_mrubyc.c.
 */
#ifndef MRBC_SRC_HAL_H_
#define MRBC_SRC_HAL_H_

#define MRBC_TICK_UNIT 1
#define MRBC_TIMESLICE_TICK_COUNT 10

#include "../../spms1_sequencer.h"

#ifdef __cplusplus
extern "C" {
#endif

#define mrbc_hal_init()        ((void)0)
#define mrbc_hal_enable_irq()  ((void)0)
#define mrbc_hal_disable_irq() ((void)0)
#define mrbc_hal_idle_cpu()    ((void)0)

#if defined(SPMS1_SCRIPT)  // a script of the user has p and puts (spms1_script.h)
int mrbc_hal_write(int fd, const void *buf, int nbytes);
#else
#define mrbc_hal_write(fd, buf, nbytes) ((void)(fd), (void)(buf), (int)(nbytes))
#endif
#define mrbc_hal_flush(fd)              ((void)(fd), 0)
void mrbc_hal_abort(const char *s);

#ifdef __cplusplus
}
#endif
#endif  // MRBC_SRC_HAL_H_
