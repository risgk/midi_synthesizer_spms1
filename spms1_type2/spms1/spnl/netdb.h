/* spnl/netdb.h -- for the MCU, made by spinel_mcu/update.sh: on the device (the Arduino build)
   Spinel's lib/newlib/netdb.h, which reads the C library's own and adds what newlib leaves out;
   elsewhere (the simulators) the computer's own <netdb.h>. Do not edit. */
#if defined(ARDUINO) || defined(PICO_ON_DEVICE)
#include "newlib/netdb.h"
#else
#include <netdb.h>
#endif
