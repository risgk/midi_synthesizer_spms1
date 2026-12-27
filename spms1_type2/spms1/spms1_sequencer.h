/*
 * MIDI Synthesizer SPMS-1 (type-2): a sequencer beside the synth, a program of core 0 that plays it by its
 * API (spms1_synth.h) as one more MIDI input (a trial)
 *
 * The same phrase in C and in Ruby, one of which is built:
 *   SPMS1_TEST_SEQUENCER_VM_NONE    in C, spms1_sequencer_c.c
 *   SPMS1_TEST_SEQUENCER_VM_MRUBYC  in Ruby, spms1_sequencer.rb, on mruby/c (spms1_sequencer_mrubyc.c)
 *   SPMS1_TEST_SEQUENCER_VM_MRUBY   the same, from the same bytecode, on mruby (spms1_sequencer_mruby.c)
 */
#ifndef SPMS1_SEQUENCER_H
#define SPMS1_SEQUENCER_H

#include <stdint.h>

#define SPMS1_TEST_SEQUENCER_VM_NONE   (0)
#define SPMS1_TEST_SEQUENCER_VM_MRUBYC (1)
#define SPMS1_TEST_SEQUENCER_VM_MRUBY  (2)

/* In the sketch on mruby/c, which takes a script of the user in place of the phrase (see SPMS1_SCRIPT below); in C elsewhere */
#ifndef SPMS1_TEST_SEQUENCER_VM
#if defined(ARDUINO_ARCH_RP2040)
#define SPMS1_TEST_SEQUENCER_VM SPMS1_TEST_SEQUENCER_VM_MRUBYC
#else
#define SPMS1_TEST_SEQUENCER_VM SPMS1_TEST_SEQUENCER_VM_NONE
#endif
#endif

/* A script of the user, in place of the phrase: the one that the editor has sent to the device ("Send to Device" of the Script
   tab), kept in the flash (spms1_script_loader.c). Without one there is nothing to run, unless this is uncommented: then it is that of
   "spms1_script_bytecode.c", which passes the MIDI on as it is (spms1_script_default.rb), or which "Save .c" saves in place of it. */
//#define SPMS1_RUN_BUILT_IN_SCRIPT

/* mruby/c then has Float, and the script the hardware of the board (spms1_script.h). */
#if defined(ARDUINO_ARCH_RP2040) && SPMS1_TEST_SEQUENCER_VM == SPMS1_TEST_SEQUENCER_VM_MRUBYC && !defined(SPMS1_SCRIPT)
#define SPMS1_SCRIPT
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Starts it: it writes its MIDI to the synth itself. Again, it does nothing. */
void spms1_sequencer_init(void);

/* Runs it until it sleeps past now_us, a clock in microseconds that may wrap; called over
   and over by one thread, once a buffer for one. */
void spms1_sequencer_run(uint32_t now_us);

/* Lets go the note that its last message left on, for a host that stops calling spms1_sequencer_run. */
void spms1_sequencer_release(void);

/* Stops the script, and gives the VM's memory, until spms1_sequencer_init starts it anew. With SPMS1_SCRIPT only. */
uint8_t *spms1_sequencer_stop(uint32_t *size);

/* 0; 1 once the script has ended; 2 an exception, 3 out of memory, 4 it could not be loaded, 5 there is none */
extern volatile int32_t g_spms1_sequencer_stopped;

#ifdef __cplusplus
}
#endif

#endif /* SPMS1_SEQUENCER_H */
