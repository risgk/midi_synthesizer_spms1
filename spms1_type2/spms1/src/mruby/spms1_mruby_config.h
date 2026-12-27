/* The settings of mruby for SPMS-1, here as the Arduino IDE gives a sketch no flags of its own */
#ifndef SPMS1_MRUBY_CONFIG_H
#define SPMS1_MRUBY_CONFIG_H

#include <stdio.h>  /* snprintf, which mruby-task uses with MRB_NO_STDIO too */

#include "../../spms1_script_vm.h"

#define MRB_NO_STDIO
#define MRB_USE_FLOAT32
#define MRB_CONSTRAINED_BASELINE_PROFILE  /* no method cache, among others, for less RAM */
#define MRB_HEAP_PAGE_SIZE 64
#if defined(ARDUINO_ARCH_RP2040)
#define MRB_USE_CUSTOM_RO_DATA_P  /* the flash (spms1_script_mruby.c) */
#define MRB_LINK_TIME_RO_DATA_P   /* or else "mruby.h" has it be FALSE all the same */
#endif
#if !defined(NDEBUG)
#define NDEBUG
#endif

#endif /* SPMS1_MRUBY_CONFIG_H */
