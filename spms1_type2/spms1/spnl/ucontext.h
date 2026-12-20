/* spnl/ucontext.h -- for the MCU, made by spinel_mcu/update.sh: on the device (the Arduino build)
   Spinel's lib/newlib/ucontext.h, which reads the C library's own and adds what newlib leaves out;
   elsewhere (the simulators) the computer's own <ucontext.h>. Do not edit. */
#ifdef ARDUINO
#include "newlib/ucontext.h"
#else
#include <ucontext.h>
#endif
