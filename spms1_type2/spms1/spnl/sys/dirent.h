/* spnl/sys/dirent.h -- for the MCU, made by spinel_mcu/update.sh: on the device (the Arduino build)
   Spinel's lib/newlib/sys/dirent.h, which reads the C library's own and adds what newlib leaves out;
   elsewhere (the simulators) the computer's own <sys/dirent.h>. Do not edit. */
#if defined(ARDUINO) || defined(PICO_ON_DEVICE)
#include "../newlib/sys/dirent.h"
#else
#include <sys/dirent.h>
#endif
