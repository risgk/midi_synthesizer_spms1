/* spnl/arpa/inet.h -- for the MCU, made by spinel_mcu/update.sh: on the device (the Arduino build)
   Spinel's lib/newlib/arpa/inet.h, which reads the C library's own and adds what newlib leaves out;
   elsewhere (the simulators) the computer's own <arpa/inet.h>. Do not edit. */
#if defined(ARDUINO) || defined(PICO_ON_DEVICE)
#include "../newlib/arpa/inet.h"
#else
#include <arpa/inet.h>
#endif
