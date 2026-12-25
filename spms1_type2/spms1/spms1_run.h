/* How the sketch and the hosts that stand in for it (sim_spinel, sim_render, web) run the synth:
   Spinel's output, spms1_main.c, written with --ext-init Spms1_main --ext-entry Spms1.process_buffer
   (see README.md), called as the contract of its header, spms1_main.h, says. Spms1_main() sets the
   synth up, once. Each buffer is a call of the entry Spms1.process_buffer (spms1_main.rb), made
   through Spms1_main_try, so that a Ruby raise comes back to the host, as its class name and
   message, rather than ending the program from inside the runtime.

   The entries are declared here rather than by including spms1_main.h, which includes all of
   spinel_rt.h. Spinel's sp_int is intptr_t in this runtime (sp_types.h), what the entry returns.

   Plain C, so that it compiles as C++ in the sketch as well. SPMS1_RAM_FUNC, which the sketch
   defines to put the code core 1 runs a buffer in RAM, is defined empty if it is not. */
#ifndef SPMS1_RUN_H
#define SPMS1_RUN_H

#include <stdint.h>

#ifndef SPMS1_RAM_FUNC
#define SPMS1_RAM_FUNC
#endif

void Spms1_main(void);
intptr_t sp_Spms1_s_process_buffer(void);
int Spms1_main_try(void (*fn)(void *), void *ctx, const char **cls, const char **msg);

static SPMS1_RAM_FUNC void spms1_process_buffer_body(void *ctx) {
  (void)ctx;
  sp_Spms1_s_process_buffer();
}

/* Makes a buffer. 0, or 1 when the synth raised, with the class name and the message in *cls and
   *msg (each may be NULL). */
static inline int spms1_process_buffer(const char **cls, const char **msg) {
  return Spms1_main_try(spms1_process_buffer_body, 0, cls, msg);
}

static SPMS1_RAM_FUNC void spms1_process_buffers_body(void *ctx) {
  (void)ctx;
  for (;;) {
    sp_Spms1_s_process_buffer();
  }
}

/* Makes buffer after buffer, for a host with a core to give to it: comes back only when the synth raised,
   as spms1_process_buffer does with 1. One Spms1_main_try for all of them, so that its setjmp, which is
   in flash, is not called a buffer. */
static inline void spms1_process_buffers(const char **cls, const char **msg) {
  Spms1_main_try(spms1_process_buffers_body, 0, cls, msg);
}

#endif /* SPMS1_RUN_H */
