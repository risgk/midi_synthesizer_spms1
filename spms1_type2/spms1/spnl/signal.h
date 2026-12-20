/* spnl/signal.h -- for the MCU, made by spinel_mcu/update.sh: on the device (the Arduino build)
   Spinel's lib/newlib/signal.h, which reads the C library's own and adds what newlib leaves out;
   elsewhere (the simulators) the computer's own <signal.h>. Do not edit. */
#ifdef ARDUINO
#include "newlib/signal.h"
#else
#include <signal.h>
#endif
