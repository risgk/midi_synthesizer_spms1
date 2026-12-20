/* spnl/netinet/tcp.h -- for the MCU, made by spinel_mcu/update.sh: on the device (the Arduino build)
   Spinel's lib/newlib/netinet/tcp.h, which reads the C library's own and adds what newlib leaves out;
   elsewhere (the simulators) the computer's own <netinet/tcp.h>. Do not edit. */
#ifdef ARDUINO
#include "../newlib/netinet/tcp.h"
#else
#include <netinet/tcp.h>
#endif
