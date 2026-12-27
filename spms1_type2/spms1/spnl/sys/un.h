/* spnl/sys/un.h -- for the MCU, made by spinel_mcu/update.sh: on the device (the Arduino build)
   Spinel's lib/newlib/sys/un.h, which reads the C library's own and adds what newlib leaves out;
   elsewhere (the simulators) the computer's own <sys/un.h>. Do not edit. */
#if defined(ARDUINO) || defined(PICO_ON_DEVICE)
#include "../newlib/sys/un.h"
#else
#include <sys/un.h>
#endif
