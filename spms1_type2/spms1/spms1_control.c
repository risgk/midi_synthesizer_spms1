/*
 * MIDI Synthesizer SPMS-1 (type-2): the VM of mruby/c that runs the MIDI handlers in Ruby
 * (spms1_control.rb) on core 0, for the hosts that define SPMS1_CONTROL_MRUBYC
 *
 * One VM, started by spms1_control_init and left waiting in Host.receive; each message the host
 * hands over (spms1_control_message, spms1_control_sysex, from the handlers in spms1_midi_state.h)
 * resumes it, and the handlers run until the loop asks Host.receive again, which, with none left,
 * stops the VM there (flag_preemption) and gives the call back. So a message is handled before the
 * call returns, as the C handlers do, on the core that called, and nothing else runs the VM.
 *
 * Host, the module the handlers call, is the MIDI state of spms1_midi_state.h: its accessors, and
 * the work on whole patches. Its arguments are taken as the integers the handlers pass, unchecked.
 */
#include <stdint.h>

#include "src/mrubyc/mrubyc.h"
#include "spms1_midi_read.h"  // SPMS1_NRPN_SIZE

// The MIDI state, defined by spms1_midi_state.h where the host includes it.
void    set_midi_note_on_pitch(uint8_t midi_ch, uint8_t midi_note_on_pitch);
uint8_t get_midi_note_on_pitch(uint8_t midi_ch);
void    set_midi_note_on_state(uint8_t midi_ch, uint8_t midi_note_on_state);
uint8_t get_midi_note_on_state(uint8_t midi_ch);
void    set_midi_pitch_bend(uint8_t midi_ch, int32_t midi_pitch_bend);
void    set_midi_cc_value(uint8_t midi_ch, uint8_t cc_number, uint8_t cc_value);
void    set_midi_nrpn_value(uint8_t midi_ch, int32_t index, uint8_t value);
uint8_t get_midi_mute(uint8_t midi_ch);
void    spms1_set_mute(uint8_t midi_ch, uint8_t on);
void    spms1_reset_patch(uint8_t midi_ch);
void    spms1_save_patch(uint8_t midi_ch, uint8_t program);
void    spms1_load_patch(uint8_t midi_ch, uint8_t program);
void    spms1_clear_program(uint8_t midi_ch, uint8_t program);
void    spms1_request_program(uint8_t midi_ch, uint8_t program);
void    spms1_request_dump(uint8_t midi_ch);
void    spms1_set_patch_name(uint8_t midi_ch, int32_t i, uint8_t c);
int32_t spms1_patch_spec_hash_byte(int32_t i);

extern const uint8_t spms1_control_bytecode[];

// The VM's memory: its objects, the bytecode's symbols and the handlers' arrays, about 9 KB of it
// used (a 64-bit host), the same after any number of messages.
#define SPMS1_CONTROL_MEMORY_SIZE (16 * 1024)
// Aligned for the doubleword loads and stores mruby/c makes in it (MRBC_REQUIRE_64BIT_ALIGNMENT),
// which fault on the Cortex-M33 where a byte array may start anywhere.
static uint8_t s_memory[SPMS1_CONTROL_MEMORY_SIZE] __attribute__((aligned(8)));
static mrbc_vm* s_vm = 0;

// The bytecode, copied to RAM before it is loaded, for the same reason as the functions: the VM
// fetches every instruction from it, and keeps pointing into it. Its size is in its header.
#define SPMS1_CONTROL_BYTECODE_MAX (8 * 1024)
static uint8_t s_bytecode[SPMS1_CONTROL_BYTECODE_MAX] __attribute__((aligned(8)));

// The message being handed over, as Host.receive gives it: the status and data bytes, or for a
// SysEx 0xF0 and its size above them, with the bytes where the host has them; -1 once taken.
static int32_t s_message = -1;
static const uint8_t* s_sysex = 0;
static uint32_t s_sysex_size = 0;

// Where the VM stopped otherwise than in Host.receive (1 an exception, 2 an abort, 3 the bytecode
// not loaded, 4 the bytecode too large): it is not
// resumed again, and the MIDI goes unhandled. For Debug Print.
volatile int32_t g_spms1_control_failed = 0;

#define ARG(n) ((int32_t)GET_INT_ARG(n))
#define CH     ((uint8_t)ARG(1))

MRBC_RAM_FUNC static void c_receive(mrbc_vm* vm, mrbc_value v[], int argc) {
  int32_t message = s_message;
  s_message = -1;
  if (message < 0) {
    vm->flag_preemption = 1;  // stop after this call, until the next message
  }
  SET_INT_RETURN(message);
}

MRBC_RAM_FUNC static void c_sysex_byte(mrbc_vm* vm, mrbc_value v[], int argc) {
  int32_t i = ARG(1);
  SET_INT_RETURN((s_sysex && i >= 0 && (uint32_t)i < s_sysex_size) ? s_sysex[i] : 0);
}

MRBC_RAM_FUNC static void c_spec_hash_byte(mrbc_vm* vm, mrbc_value v[], int argc) {
  SET_INT_RETURN(spms1_patch_spec_hash_byte(ARG(1)));
}

MRBC_RAM_FUNC static void c_nrpn_size(mrbc_vm* vm, mrbc_value v[], int argc) {
  SET_INT_RETURN(SPMS1_NRPN_SIZE);
}

MRBC_RAM_FUNC static void c_get_midi_note_on_pitch(mrbc_vm* vm, mrbc_value v[], int argc) {
  SET_INT_RETURN(get_midi_note_on_pitch(CH));
}

MRBC_RAM_FUNC static void c_get_midi_note_on_state(mrbc_vm* vm, mrbc_value v[], int argc) {
  SET_INT_RETURN(get_midi_note_on_state(CH));
}

MRBC_RAM_FUNC static void c_get_midi_mute(mrbc_vm* vm, mrbc_value v[], int argc) {
  SET_INT_RETURN(get_midi_mute(CH));
}

#define VOID_METHOD(name, call) \
  MRBC_RAM_FUNC static void c_##name(mrbc_vm* vm, mrbc_value v[], int argc) { call; SET_NIL_RETURN(); }

VOID_METHOD(set_midi_note_on_pitch, set_midi_note_on_pitch(CH, (uint8_t)ARG(2)))
VOID_METHOD(set_midi_note_on_state, set_midi_note_on_state(CH, (uint8_t)ARG(2)))
VOID_METHOD(set_midi_pitch_bend,    set_midi_pitch_bend(CH, ARG(2)))
VOID_METHOD(set_midi_cc_value,      set_midi_cc_value(CH, (uint8_t)ARG(2), (uint8_t)ARG(3)))
VOID_METHOD(set_midi_nrpn_value,    set_midi_nrpn_value(CH, ARG(2), (uint8_t)ARG(3)))
VOID_METHOD(set_mute,               spms1_set_mute(CH, (uint8_t)ARG(2)))
VOID_METHOD(reset_patch,            spms1_reset_patch(CH))
VOID_METHOD(save_patch,             spms1_save_patch(CH, (uint8_t)ARG(2)))
VOID_METHOD(load_patch,             spms1_load_patch(CH, (uint8_t)ARG(2)))
VOID_METHOD(clear_program,          spms1_clear_program(CH, (uint8_t)ARG(2)))
VOID_METHOD(request_program,        spms1_request_program(CH, (uint8_t)ARG(2)))
VOID_METHOD(request_dump,           spms1_request_dump(CH))
VOID_METHOD(set_patch_name,         spms1_set_patch_name(CH, ARG(2), (uint8_t)ARG(3)))

void mrbc_hal_abort(const char* s) {
  (void)s;
  g_spms1_control_failed = 2;
  for (;;) {
  }
}

void spms1_control_init(void);

// The longest a message took (spms1_control_message, spms1_control_sysex), by a clock the host may
// give (in microseconds; none by default), for Debug Print, which clears it.
__attribute__((weak)) uint32_t spms1_control_clock_us(void) {
  return 0;
}
uint32_t g_spms1_control_max_us = 0;

MRBC_RAM_FUNC static void spms1_control_timed_run(void);

// Runs the VM until it waits in Host.receive again; started first if no host started it.
MRBC_RAM_FUNC static void spms1_control_run(void) {
  if (!s_vm && !g_spms1_control_failed) {
    spms1_control_init();  // which runs it, the message given included
    return;
  }
  if (!s_vm || g_spms1_control_failed) {
    return;
  }
  s_vm->flag_preemption = 0;
  if (mrbc_vm_run(s_vm) != 0 || mrbc_israised(s_vm)) {
    g_spms1_control_failed = 1;
  }
}

void spms1_control_init(void) {
  if (s_vm || g_spms1_control_failed) {
    return;
  }
  mrbc_init_alloc(s_memory, sizeof(s_memory));
  mrbc_init_global();
  mrbc_init_class();

  mrbc_class* host = mrbc_define_module(0, "Host");
  static const struct {
    const char* name;
    mrbc_func_t func;
  } methods[] = {
    {"receive", c_receive},
    {"sysex_byte", c_sysex_byte},
    {"spec_hash_byte", c_spec_hash_byte},
    {"nrpn_size", c_nrpn_size},
    {"get_midi_note_on_pitch", c_get_midi_note_on_pitch},
    {"get_midi_note_on_state", c_get_midi_note_on_state},
    {"get_midi_mute", c_get_midi_mute},
    {"set_midi_note_on_pitch", c_set_midi_note_on_pitch},
    {"set_midi_note_on_state", c_set_midi_note_on_state},
    {"set_midi_pitch_bend", c_set_midi_pitch_bend},
    {"set_midi_cc_value", c_set_midi_cc_value},
    {"set_midi_nrpn_value", c_set_midi_nrpn_value},
    {"set_mute", c_set_mute},
    {"reset_patch", c_reset_patch},
    {"save_patch", c_save_patch},
    {"load_patch", c_load_patch},
    {"clear_program", c_clear_program},
    {"request_program", c_request_program},
    {"request_dump", c_request_dump},
    {"set_patch_name", c_set_patch_name},
  };
  for (unsigned i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i) {
    mrbc_define_method(0, host, methods[i].name, methods[i].func);
  }

  s_vm = mrbc_vm_open(0);
  const uint8_t* b = spms1_control_bytecode;
  uint32_t size = ((uint32_t)b[8] << 24) | ((uint32_t)b[9] << 16) | ((uint32_t)b[10] << 8) | b[11];
  if (size > sizeof(s_bytecode)) {
    g_spms1_control_failed = 4;
    return;
  }
  for (uint32_t i = 0; i < size; ++i) {
    s_bytecode[i] = b[i];
  }
  if (!s_vm || mrbc_load_mrb(s_vm, s_bytecode) != 0) {
    g_spms1_control_failed = 3;
    return;
  }
  mrbc_vm_begin(s_vm);
  spms1_control_run();  // the constants and the arrays, and a message given, up to Host.receive
}

MRBC_RAM_FUNC static void spms1_control_timed_run(void) {
  uint32_t start = spms1_control_clock_us();
  spms1_control_run();
  uint32_t elapsed = spms1_control_clock_us() - start;
  if (elapsed > g_spms1_control_max_us) {
    g_spms1_control_max_us = elapsed;
  }
}

MRBC_RAM_FUNC void spms1_control_message(uint8_t status, uint8_t data_1, uint8_t data_2) {
  s_message = (int32_t)status | ((int32_t)data_1 << 8) | ((int32_t)data_2 << 16);
  spms1_control_timed_run();
  s_message = -1;
}

MRBC_RAM_FUNC void spms1_control_sysex(const uint8_t* data, uint32_t size) {
  if (size > 0xFFFF) {
    return;
  }
  s_sysex = data;
  s_sysex_size = size;
  s_message = 0xF0 | (int32_t)(size << 8);
  spms1_control_timed_run();
  s_message = -1;
  s_sysex = 0;
  s_sysex_size = 0;
}
