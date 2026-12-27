/* spnl/sys/socket.h -- for the MCU, made by spinel_mcu/update.sh: on the device (the Arduino build)
   Spinel's lib/newlib/sys/socket.h, which reads the C library's own and adds what newlib leaves out;
   elsewhere (the simulators) the computer's own <sys/socket.h>. Do not edit. */
#if defined(ARDUINO) || defined(PICO_ON_DEVICE)
#include "../newlib/sys/socket.h"
#else
#include <sys/socket.h>
#endif
