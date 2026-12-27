/* The settings of mruby for SPMS-1, here as the Arduino IDE gives a sketch no flags of its own */
#ifndef SPMS1_MRUBY_CONFIG_H
#define SPMS1_MRUBY_CONFIG_H

#include "../../spms1_sequencer.h"

#define MRB_NO_STDIO
#define MRB_USE_FLOAT32
#define MRB_CONSTRAINED_BASELINE_PROFILE  /* no method cache, among others, for less RAM */
#define MRB_HEAP_PAGE_SIZE 64
#if !defined(NDEBUG)
#define NDEBUG
#endif

#endif /* SPMS1_MRUBY_CONFIG_H */
