/* spnl/stdio.h -- for the MCU, made by spinel_mcu/update.sh: on the device (the Arduino build)
   Spinel's lib/newlib/stdio.h, which reads the C library's own and adds what newlib leaves out;
   elsewhere (the simulators) the computer's own <stdio.h>. Do not edit. */
#if defined(ARDUINO) || defined(PICO_ON_DEVICE)
#include "newlib/stdio.h"
#else
#include <stdio.h>
#endif
