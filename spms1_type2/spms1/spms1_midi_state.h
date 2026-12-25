/*
 * MIDI Synthesizer SPMS-1 (type-2): the MIDI state the synth reads through ffi_func, and the
 * handlers that fill it
 *
 * Included once per program, by spms1.ino (inside its extern "C") and by the hosts that stand
 * in for it: sim_spinel, sim_render and web. They all keep the MIDI the same way, so a change here
 * reaches the device and every simulator at once. sim_cruby keeps its own copy, in Ruby.
 *
 * Plain C, so that it compiles as C++ in the sketch as well.
 */
#ifndef SPMS1_MIDI_STATE_H
#define SPMS1_MIDI_STATE_H

#include <stdint.h>

#include "spms1_midi_read.h"  // get_midi_cc_value and get_midi_nrpn_value, inline

// Where the accessors the synth calls go. The sketch defines it to put them in RAM, next to the
// synth's own code: in flash they would be fetched through the XIP cache, which core 0's MIDI and
// USB code shares and evicts. The simulators leave it empty.
#ifndef SPMS1_RAM_FUNC
#define SPMS1_RAM_FUNC
#endif

uint8_t  g_midi_note_on_pitch[16]  = {60, 60, 60, 60, 60, 60, 60, 60, 60, 60, 60, 60, 60, 60, 60, 60};
uint8_t  g_midi_note_on_state[16]  = {0};
// The note held before the one sounding, which comes back when that one is let go, or
// SPMS1_NO_NOTE. One note is remembered, no more: enough for a trill.
#define SPMS1_NO_NOTE (0xFF)
uint8_t  g_midi_note_prev_pitch[16] = {SPMS1_NO_NOTE, SPMS1_NO_NOTE, SPMS1_NO_NOTE, SPMS1_NO_NOTE,
                                       SPMS1_NO_NOTE, SPMS1_NO_NOTE, SPMS1_NO_NOTE, SPMS1_NO_NOTE,
                                       SPMS1_NO_NOTE, SPMS1_NO_NOTE, SPMS1_NO_NOTE, SPMS1_NO_NOTE,
                                       SPMS1_NO_NOTE, SPMS1_NO_NOTE, SPMS1_NO_NOTE, SPMS1_NO_NOTE};
uint8_t  g_midi_cc_values[16][128] = {{0}};
// Pitch bend arrives 14-bit and centered, and the MIDI library hands it over already signed,
// so it is kept that way rather than folded into the 7-bit tables above.
int16_t  g_midi_pitch_bend[16]     = {0};

// NRPN parameter numbers are (category << 7) | LSB, where the MSB is 112 (0x70) + category: MSB
// 112-116 for categories 0-4, clear of the NRPNs of GS and XG (MSB 1 and 20-31) and of the low MSBs
// other synths tend to use, so 640 entries cover it. Values are 7-bit, filled from CC 6. MSB 117,
// category 5, has the system entries, which are not kept in the table (see below).
#define SPMS1_NRPN_MSB_BASE (112)
uint8_t  g_midi_nrpn_values[16][SPMS1_NRPN_SIZE] = {{0}};
uint8_t  g_midi_nrpn_msb[16]            = {0};
uint8_t  g_midi_nrpn_lsb[16]            = {0};
uint8_t  g_midi_nrpn_selected[16]       = {0};  // 0 until CC 99 or 98 arrives, and again after an RPN
// When each slot of the run order (NRPN category 0) was last written, as a count of such writes on
// its channel, so the synth can tell which of two slots naming one module was written later: the
// last write wins, wherever its slot is. 0 is a slot never written. The count passes the int32 the
// synth reads it as after 2 billion writes, which no patch editing reaches.
#define SPMS1_RUN_ORDER_SIZE (32)
// The program that the next Save or Load acts on, as NRPN 117/4 gives it before them, #0 at
// power-up and again after each (there is no program the synth is "on": a Program Change only puts
// one back); and the name of the patch, which a SysEx sets (see below) and a Save keeps with it (see the
// patch image): printable ASCII, 0 after it, all 0 for none.
#define SPMS1_PATCH_NAME_SIZE (32)
uint8_t  g_midi_program_target[16] = {0};
uint8_t  g_spms1_patch_name[16][SPMS1_PATCH_NAME_SIZE] = {{0}};
uint32_t g_midi_run_order_writes[16]                       = {0};
uint32_t g_midi_run_order_written[16][SPMS1_RUN_ORDER_SIZE] = {{0}};

// NRPN category 5 (MSB 117), the system entries, which act rather than hold a part of the patch,
// so they are not kept in the NRPN table and a patch does not include them. Entry 0, Mute, mutes
// the output at 64-127 and unmutes it at 0-63, for while a patch is sent; entry 1, Reset, puts
// Initial, the neutral patch, on at 64-127 (reset_midi_patch); entry 2, Save, keeps
// the patch in the flash at 64-127, as the program that entry 4, Program, gives, and entry 3,
// Load, puts that program back, both only while Mute is on, so that no stray message saves or
// loads (see the patch image below); entry 4, Program, gives the program #0-7 that the next Save
// or Load acts on (0-7; 8-127 are ignored), #0 again after it; entry 5, Clear, makes that program
// not kept at 64-127, only while Mute is on, as Save; entry 6, Dump, sends the patch of the channel
// back at 64-127 (see spms1_request_dump below), by the host that can.
#define SPMS1_NRPN_SYSTEM_MSB     (SPMS1_NRPN_MSB_BASE + 5)
#define SPMS1_NRPN_SYSTEM_MUTE    (0)
#define SPMS1_NRPN_SYSTEM_RESET   (1)
#define SPMS1_NRPN_SYSTEM_SAVE    (2)
#define SPMS1_NRPN_SYSTEM_LOAD    (3)
#define SPMS1_NRPN_SYSTEM_PROGRAM (4)
#define SPMS1_NRPN_SYSTEM_CLEAR   (5)
#define SPMS1_NRPN_SYSTEM_DUMP    (6)
// Mute, and how many times Mute on has arrived, which the synth tells apart by the count changing,
// so that a Mute on is never missed, however soon Mute off follows it.
uint8_t  g_midi_mute[16]            = {0};
uint32_t g_midi_mute_count[16]      = {0};

SPMS1_RAM_FUNC void set_midi_note_on_pitch(uint8_t midi_ch, uint8_t midi_note_on_pitch) {
  if (midi_ch >= 16) {
    return;
  }

  g_midi_note_on_pitch[midi_ch] = midi_note_on_pitch;
}

SPMS1_RAM_FUNC uint8_t get_midi_note_on_pitch(uint8_t midi_ch) {
  if (midi_ch >= 16) {
    return 0;
  }

  return g_midi_note_on_pitch[midi_ch];
}

SPMS1_RAM_FUNC void set_midi_note_on_state(uint8_t midi_ch, uint8_t midi_note_on_state) {
  if (midi_ch >= 16) {
    return;
  }

  g_midi_note_on_state[midi_ch] = midi_note_on_state;
}

SPMS1_RAM_FUNC uint8_t get_midi_note_on_state(uint8_t midi_ch) {
  if (midi_ch >= 16) {
    return 0;
  }

  return g_midi_note_on_state[midi_ch];
}

SPMS1_RAM_FUNC void set_midi_pitch_bend(uint8_t midi_ch, int32_t midi_pitch_bend) {
  if (midi_ch >= 16) {
    return;
  }

  g_midi_pitch_bend[midi_ch] = (int16_t)midi_pitch_bend;
}

SPMS1_RAM_FUNC int32_t get_midi_pitch_bend(uint8_t midi_ch) {
  if (midi_ch >= 16) {
    return 0;
  }

  return g_midi_pitch_bend[midi_ch];
}

SPMS1_RAM_FUNC void set_midi_cc_value(uint8_t midi_ch, uint8_t cc_number, uint8_t cc_value) {
  if (midi_ch >= 16) {
    return;
  }

  if (cc_number >= 128) {
    return;
  }

  g_midi_cc_values[midi_ch][cc_number] = cc_value;
}

SPMS1_RAM_FUNC void set_midi_nrpn_value(uint8_t midi_ch, int32_t index, uint8_t value) {
  if (midi_ch >= 16) {
    return;
  }

  if (index < 0 || index >= SPMS1_NRPN_SIZE) {
    return;
  }

  g_midi_nrpn_values[midi_ch][index] = value;
  if (index < SPMS1_RUN_ORDER_SIZE) {
    g_midi_run_order_written[midi_ch][index] = ++g_midi_run_order_writes[midi_ch];
  }
}

SPMS1_RAM_FUNC int32_t get_midi_run_order_written(uint8_t midi_ch, int32_t slot) {
  if (midi_ch >= 16) {
    return 0;
  }

  if (slot < 0 || slot >= SPMS1_RUN_ORDER_SIZE) {
    return 0;
  }

  return (int32_t)g_midi_run_order_written[midi_ch][slot];
}

SPMS1_RAM_FUNC uint8_t get_midi_mute(uint8_t midi_ch) {
  if (midi_ch >= 16) {
    return 0;
  }

  return g_midi_mute[midi_ch];
}

SPMS1_RAM_FUNC int32_t get_midi_mute_count(uint8_t midi_ch) {
  if (midi_ch >= 16) {
    return 0;
  }

  return (int32_t)g_midi_mute_count[midi_ch];
}

// The default patch, from spms1_patch.yaml, as spms1_write_default_patch in spms1_patch.rb writes
// it at power-up.
#include "spms1_default_patch.h"

// The name of a factory program or of Initial, as that of the patch.
static void spms1_set_fixed_patch_name(uint8_t midi_ch, const spms1_fixed_patch_t* patch) {
  int32_t end = 0;
  for (int32_t i = 0; i < SPMS1_PATCH_NAME_SIZE; ++i) {
    end = end || patch->name[i] == 0;
    g_spms1_patch_name[midi_ch][i] = end ? 0 : (uint8_t)patch->name[i];
  }
}

// Puts a factory program or Initial on a channel, with its name: the NRPN table, the times the run
// order was written and the CC values as they are at power-up -- every entry and CC to 0, and then
// the default patch and the values its CCs power up at -- and then the values it has in place of
// those. The notes, Pitch Bend, the NRPN selection, Mute and the program are kept.
static void spms1_put_fixed_patch(uint8_t midi_ch, const spms1_fixed_patch_t* patch) {
  if (midi_ch >= 16) {
    return;
  }

  for (int32_t i = 0; i < SPMS1_NRPN_SIZE; ++i) {
    g_midi_nrpn_values[midi_ch][i] = 0;
  }
  g_midi_run_order_writes[midi_ch] = 0;
  for (int32_t i = 0; i < SPMS1_RUN_ORDER_SIZE; ++i) {
    g_midi_run_order_written[midi_ch][i] = 0;
  }
  for (int32_t i = 0; i < 128; ++i) {
    g_midi_cc_values[midi_ch][i] = 0;
  }

  for (uint32_t i = 0; i < sizeof(g_spms1_default_nrpn) / sizeof(g_spms1_default_nrpn[0]); ++i) {
    set_midi_nrpn_value(midi_ch, g_spms1_default_nrpn[i][0], (uint8_t)g_spms1_default_nrpn[i][1]);
  }
  for (uint32_t i = 0; i < sizeof(g_spms1_default_cc) / sizeof(g_spms1_default_cc[0]); ++i) {
    set_midi_cc_value(midi_ch, g_spms1_default_cc[i][0], g_spms1_default_cc[i][1]);
  }
  for (uint32_t i = 0; i < patch->size; ++i) {
    set_midi_nrpn_value(midi_ch, 512 + patch->values[i][0], patch->values[i][2]);
    if (patch->values[i][1]) {
      set_midi_cc_value(midi_ch, patch->values[i][1], patch->values[i][2]);
    }
  }
  spms1_set_fixed_patch_name(midi_ch, patch);
}

// Reset: Initial. The synth may read the tables while they are rewritten, so a reset is sent
// between Mute and unmute to be heard as silence.
void reset_midi_patch(uint8_t midi_ch) {
  spms1_put_fixed_patch(midi_ch, &g_spms1_initial_patch);
}

// ---- The programs kept in the flash ----
//
// Eight patches, the programs #0-7, each kept by the host in a 4 KB sector of its own as a patch
// image. Program #0 is loaded at power-up over the default patch, the factory program #8, and a
// Program Change #0-7 puts another back while the synth fades the output out and in
// (load_program_patch); one to a #0-7 not kept, the factory program 8 above it (#8 for #0), or
// Initial while there is none. The image,
// little-endian:
//   0-3    "SPM2", the magic
//   4      the version of the layout, 1
//   5      how many NRPN categories follow, 5 (0-4)
//   6-7    reserved, 0
//   8-11   the size of the payload, from 32
//   12-15  the FNV-1a hash of the payload
//   16-19  SPMS1_PATCH_SPEC_HASH of the sketch that saved it: its numbers, as patch_gen hashes them
//   20-31  reserved, 0
//   32-    the payload: the NRPN table, 128 entries a category; the 128 CC values, those of the
//          CCs the controls have, but a performance control's (the Mod Wheel's and Breath's), and 0 for the
//          rest; for each of the 32 run order slots, when it was written as a rank (1 the first, 0
//          never); and the name, 32 bytes, printable ASCII, 0 after it (see the SysEx below)
// The rest of the 4 KB is 0, room for a later layout. An image is loaded only by a sketch with the
// same layout and the same SPMS1_PATCH_SPEC_HASH, which a sketch numbered otherwise does not have:
// its numbers would read the patch as another. Such a sketch starts with the default patch, and
// the image stays in the flash until the next Save of that program.
#define SPMS1_PATCH_IMAGE_SIZE       (4096)
#define SPMS1_PATCH_IMAGE_VERSION    (1)
#define SPMS1_PATCH_IMAGE_HEADER     (32)
#define SPMS1_PATCH_IMAGE_CATEGORIES (SPMS1_NRPN_SIZE / 128)
#define SPMS1_PATCH_IMAGE_TAIL       (128 + SPMS1_RUN_ORDER_SIZE + SPMS1_PATCH_NAME_SIZE)
#define SPMS1_PROGRAMS               (8)
#define SPMS1_PROGRAMS_ALL           (16)  // with the factory programs, from #8

// The image of the patch to save, made as Save arrives, with its program, and how many times Save
// has arrived, which the synth tells apart by the count changing: it writes the image when the
// output is silent, through spms1_storage_write (store_patch_image), as writing the flash stops
// both cores.
uint8_t  g_spms1_patch_image[SPMS1_PATCH_IMAGE_SIZE] = {0};
uint8_t  g_spms1_patch_image_program = 0;
uint32_t g_midi_save_count[16] = {0};

// A Program Change: to which program, and how many have arrived, which the synth tells
// apart by the count changing: it fades the output out, puts the program back with the output
// silent (load_program_patch), and fades it in again. A later one before that wins.
uint8_t  g_midi_program_pending[16] = {0};
uint32_t g_midi_program_count[16]   = {0};

// The host keeps the images: the sketch in sectors of the flash of its own, the simulators in RAM,
// below, unless the host says it has its own. spms1_storage_data is the image of a program kept,
// read where it is, or NULL while there is none to read.
const uint8_t* spms1_storage_data(int32_t program);
void spms1_storage_write(int32_t program, const uint8_t* image);
#if !defined(SPMS1_STORAGE_PROVIDED)
static uint8_t s_spms1_storage[SPMS1_PROGRAMS][SPMS1_PATCH_IMAGE_SIZE] = {{0}};
const uint8_t* spms1_storage_data(int32_t program) {
  if (program < 0 || program >= SPMS1_PROGRAMS) {
    return 0;
  }
  return s_spms1_storage[program];
}
void spms1_storage_write(int32_t program, const uint8_t* image) {
  if (program < 0 || program >= SPMS1_PROGRAMS) {
    return;
  }
  for (int32_t i = 0; i < SPMS1_PATCH_IMAGE_SIZE; ++i) {
    s_spms1_storage[program][i] = image[i];
  }
}
#endif  // !defined(SPMS1_STORAGE_PROVIDED)

static uint32_t spms1_fnv1a(const uint8_t* data, uint32_t size) {
  uint32_t hash = 2166136261u;
  for (uint32_t i = 0; i < size; ++i) {
    hash = (hash ^ data[i]) * 16777619u;
  }
  return hash;
}

static void spms1_put_u32(uint8_t* p, uint32_t v) {
  p[0] = (uint8_t)v;
  p[1] = (uint8_t)(v >> 8);
  p[2] = (uint8_t)(v >> 16);
  p[3] = (uint8_t)(v >> 24);
}

static uint32_t spms1_get_u32(const uint8_t* p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

// The patch of a channel as an image, in g_spms1_patch_image.
void spms1_make_patch_image(uint8_t midi_ch) {
  uint8_t* image = g_spms1_patch_image;
  for (int32_t i = 0; i < SPMS1_PATCH_IMAGE_SIZE; ++i) {
    image[i] = 0;
  }
  uint8_t* p = image + SPMS1_PATCH_IMAGE_HEADER;
  for (int32_t i = 0; i < SPMS1_NRPN_SIZE; ++i) {
    *p++ = g_midi_nrpn_values[midi_ch][i];
  }
  // The CCs of the controls, but those of the performance controls, which stay 0.
  for (uint32_t i = 0; i < sizeof(g_spms1_saved_cc_entries); ++i) {
    uint8_t cc = g_midi_nrpn_values[midi_ch][384 + g_spms1_saved_cc_entries[i]];
    if (cc > 0 && cc < 128) {
      p[cc] = g_midi_cc_values[midi_ch][cc];
    }
  }
  p += 128;
  // Each slot's rank: how many slots were written no later than it, so the first is 1.
  for (int32_t slot = 0; slot < SPMS1_RUN_ORDER_SIZE; ++slot) {
    uint32_t written = g_midi_run_order_written[midi_ch][slot];
    uint8_t rank = 0;
    if (written) {
      for (int32_t other = 0; other < SPMS1_RUN_ORDER_SIZE; ++other) {
        uint32_t w = g_midi_run_order_written[midi_ch][other];
        rank += (w && w <= written) ? 1 : 0;
      }
    }
    *p++ = rank;
  }
  for (int32_t i = 0; i < SPMS1_PATCH_NAME_SIZE; ++i) {
    *p++ = g_spms1_patch_name[midi_ch][i];
  }
  uint32_t payload = (uint32_t)(p - (image + SPMS1_PATCH_IMAGE_HEADER));
  image[0] = 'S';
  image[1] = 'P';
  image[2] = 'M';
  image[3] = '2';
  image[4] = SPMS1_PATCH_IMAGE_VERSION;
  image[5] = SPMS1_PATCH_IMAGE_CATEGORIES;
  spms1_put_u32(image + 8, payload);
  spms1_put_u32(image + 12, spms1_fnv1a(image + SPMS1_PATCH_IMAGE_HEADER, payload));
  spms1_put_u32(image + 16, SPMS1_PATCH_SPEC_HASH);
}

// Whether an image is one this sketch can read: not a patch never saved, an image damaged, or one
// saved by a sketch numbered otherwise.
int32_t spms1_patch_image_valid(const uint8_t* image) {
  uint32_t payload = SPMS1_PATCH_IMAGE_CATEGORIES * 128 + SPMS1_PATCH_IMAGE_TAIL;
  return image && image[0] == 'S' && image[1] == 'P' && image[2] == 'M' && image[3] == '2' &&
         image[4] == SPMS1_PATCH_IMAGE_VERSION && image[5] == SPMS1_PATCH_IMAGE_CATEGORIES &&
         spms1_get_u32(image + 8) == payload && spms1_get_u32(image + 16) == SPMS1_PATCH_SPEC_HASH &&
         spms1_get_u32(image + 12) == spms1_fnv1a(image + SPMS1_PATCH_IMAGE_HEADER, payload);
}

// Puts the patch in an image on a channel, over the default patch, and says whether the image was
// one this sketch can read: one that is not leaves the patch as it was.
int32_t spms1_apply_patch_image(uint8_t midi_ch, const uint8_t* image) {
  if (midi_ch >= 16 || !spms1_patch_image_valid(image)) {
    return 0;
  }

  // The whole table, the CC values and the name come from the image, so the default patch is not
  // written first: the result is the same as over it, at a little more than half the cost.
  const uint8_t* nrpn = image + SPMS1_PATCH_IMAGE_HEADER;
  const uint8_t* tail = nrpn + SPMS1_NRPN_SIZE;
  // The table as it is, and the CC values; the run order written again by rank, below.
  for (int32_t i = 0; i < SPMS1_NRPN_SIZE; ++i) {
    g_midi_nrpn_values[midi_ch][i] = nrpn[i];
  }
  for (int32_t i = 0; i < 128; ++i) {
    g_midi_cc_values[midi_ch][i] = tail[i];
  }
  // The run order written again slot by slot in the order it was, so that the last write still
  // wins where a module is listed twice. A slot never written holds what the image does, and its
  // time stays 0.
  const uint8_t* ranks = tail + 128;
  g_midi_run_order_writes[midi_ch] = 0;
  for (int32_t slot = 0; slot < SPMS1_RUN_ORDER_SIZE; ++slot) {
    g_midi_run_order_written[midi_ch][slot] = 0;
  }
  // The slot of each rank first, in one pass (a Save gives each slot written a rank of its own;
  // of two slots with the same rank, the later is written), then the slots in the order of rank.
  int8_t slot_of_rank[SPMS1_RUN_ORDER_SIZE + 1];
  for (int32_t rank = 0; rank <= SPMS1_RUN_ORDER_SIZE; ++rank) {
    slot_of_rank[rank] = -1;
  }
  for (int32_t slot = 0; slot < SPMS1_RUN_ORDER_SIZE; ++slot) {
    if (ranks[slot] >= 1 && ranks[slot] <= SPMS1_RUN_ORDER_SIZE) {
      slot_of_rank[ranks[slot]] = (int8_t)slot;
    }
  }
  for (int32_t rank = 1; rank <= SPMS1_RUN_ORDER_SIZE; ++rank) {
    if (slot_of_rank[rank] >= 0) {
      set_midi_nrpn_value(midi_ch, slot_of_rank[rank], nrpn[slot_of_rank[rank]]);
    }
  }
  const uint8_t* name = ranks + SPMS1_RUN_ORDER_SIZE;
  for (int32_t i = 0; i < SPMS1_PATCH_NAME_SIZE; ++i) {
    g_spms1_patch_name[midi_ch][i] = name[i];
  }
  return 1;
}

// Load and a Program Change: the program kept in the flash; for a #0-7 not kept, the factory program
// 8 above it, so that #0 is what the synth powers up with; or Initial if there is none.
static void spms1_put_program(uint8_t midi_ch, uint8_t program) {
  if (program < SPMS1_PROGRAMS) {
    if (spms1_apply_patch_image(midi_ch, spms1_storage_data(program))) {
      return;
    }
    program += SPMS1_PROGRAMS;
  }
  const spms1_fixed_patch_t* patch = &g_spms1_initial_patch;
  for (uint32_t i = 0; i < sizeof(g_spms1_factory_programs) / sizeof(g_spms1_factory_programs[0]); ++i) {
    if (g_spms1_factory_programs[i].program == program) {
      patch = &g_spms1_factory_programs[i];
    }
  }
  spms1_put_fixed_patch(midi_ch, patch);
}

// Power-up: program #0, if it is kept; if not, the default patch that the synth has written stays,
// as the factory program #8 that it is, by its name.
void load_saved_patch(uint8_t midi_ch) {
  if (midi_ch >= 16) {
    return;
  }
  if (!spms1_apply_patch_image(midi_ch, spms1_storage_data(0))) {
    spms1_set_fixed_patch_name(midi_ch, &g_spms1_factory_programs[0]);
  }
}

// The synth, with the output silent after a Save: the image made then goes to the flash, as the
// program given when the Save arrived. The host leaves the flash alone if it holds the same
// image already.
void store_patch_image(uint8_t midi_ch) {
  (void)midi_ch;
  spms1_storage_write(g_spms1_patch_image_program, g_spms1_patch_image);
}

// A Program Change #0-15 has the synth put the program on (see g_midi_program_count): one kept,
// a factory program (for a #0-7 not kept too, the one 8 above), or Initial if there is none.
// #16-127 are ignored.
void request_midi_program(uint8_t midi_ch, uint8_t program) {
  if (midi_ch >= 16 || program >= SPMS1_PROGRAMS_ALL) {
    return;
  }
  g_midi_program_pending[midi_ch] = program;
  ++g_midi_program_count[midi_ch];
}

SPMS1_RAM_FUNC int32_t get_midi_program_count(uint8_t midi_ch) {
  if (midi_ch >= 16) {
    return 0;
  }

  return (int32_t)g_midi_program_count[midi_ch];
}

// The synth, with the output silent after a Program Change: the program it asked for, put back.
void load_program_patch(uint8_t midi_ch) {
  if (midi_ch >= 16) {
    return;
  }
  spms1_put_program(midi_ch, g_midi_program_pending[midi_ch]);
}

SPMS1_RAM_FUNC int32_t get_midi_save_count(uint8_t midi_ch) {
  if (midi_ch >= 16) {
    return 0;
  }

  return (int32_t)g_midi_save_count[midi_ch];
}

// Dump (NRPN 117/6): the host sends the patch of the channel back, as the editor sends a patch,
// so that the editor can get it: the run order, the slots never written first and then the others
// in the order that they were written (so that the last write still wins where two name one module),
// the other entries of the patch (g_spms1_patch_entries) by NRPN, the values of the CCs that the
// controls have (but those of the NRPN and the Channel Mode), and the name by SysEx. The sketch
// sends them by the port that Dump came from (see spms1.ino); the simulators and SPMS-1 Web, which
// send no MIDI, do nothing.
void spms1_request_dump(uint8_t midi_ch);
#if !defined(SPMS1_DUMP_PROVIDED)
void spms1_request_dump(uint8_t midi_ch) {
  (void)midi_ch;
}
#endif  // !defined(SPMS1_DUMP_PROVIDED)

// The system entries' actions, by the program they act on, for the handlers below and for those
// in Ruby (spms1_control.rb), which keep the program given by entry 4 themselves.
SPMS1_RAM_FUNC void set_midi_mute(uint8_t midi_ch, uint8_t on) {
  if (midi_ch >= 16) {
    return;
  }
  g_midi_mute[midi_ch] = on ? 1 : 0;
  if (on) {
    ++g_midi_mute_count[midi_ch];
  }
}

void save_midi_patch(uint8_t midi_ch, uint8_t program) {
  if (midi_ch >= 16) {
    return;
  }
  spms1_make_patch_image(midi_ch);
  g_spms1_patch_image_program = program;
  ++g_midi_save_count[midi_ch];
}

void load_midi_patch(uint8_t midi_ch, uint8_t program) {
  if (midi_ch >= 16) {
    return;
  }
  spms1_put_program(midi_ch, program);
}

// An image of all 0, which no sketch reads, written as a Save writes one.
void clear_midi_program(uint8_t midi_ch, uint8_t program) {
  if (midi_ch >= 16) {
    return;
  }
  for (int32_t i = 0; i < SPMS1_PATCH_IMAGE_SIZE; ++i) {
    g_spms1_patch_image[i] = 0;
  }
  g_spms1_patch_image_program = program;
  ++g_midi_save_count[midi_ch];
}

// The system entries of NRPN category 5.
void handle_midi_nrpn_system(uint8_t midi_ch, uint8_t lsb, uint8_t value) {
  if (lsb == SPMS1_NRPN_SYSTEM_MUTE) {
    set_midi_mute(midi_ch, value >= 64);
  } else if (lsb == SPMS1_NRPN_SYSTEM_RESET && value >= 64) {
    reset_midi_patch(midi_ch);
  } else if (lsb == SPMS1_NRPN_SYSTEM_SAVE && value >= 64 && g_midi_mute[midi_ch]) {
    save_midi_patch(midi_ch, g_midi_program_target[midi_ch]);
    g_midi_program_target[midi_ch] = 0;
  } else if (lsb == SPMS1_NRPN_SYSTEM_LOAD && value >= 64 && g_midi_mute[midi_ch]) {
    load_midi_patch(midi_ch, g_midi_program_target[midi_ch]);
    g_midi_program_target[midi_ch] = 0;
  } else if (lsb == SPMS1_NRPN_SYSTEM_PROGRAM && value < SPMS1_PROGRAMS) {
    g_midi_program_target[midi_ch] = value;
  } else if (lsb == SPMS1_NRPN_SYSTEM_CLEAR && value >= 64 && g_midi_mute[midi_ch]) {
    clear_midi_program(midi_ch, g_midi_program_target[midi_ch]);
    g_midi_program_target[midi_ch] = 0;
  } else if (lsb == SPMS1_NRPN_SYSTEM_DUMP && value >= 64) {
    spms1_request_dump(midi_ch);
  }
}

// CC 99 and 98 select a parameter, in either order, and CC 6 commits a value to it. CC 38 is
// ignored because every value here is 7-bit, and CC 96/97 are not implemented. CC 101 and 100
// select an RPN instead, which must not leave a following CC 6 looking like NRPN data. The CCs
// are still stored by set_midi_cc_value as well, so a patch may read them as ordinary controls.
void handle_midi_nrpn_cc(uint8_t midi_ch, uint8_t number, uint8_t value) {
  if (midi_ch >= 16) {
    return;
  }

  if (number == 99) {
    g_midi_nrpn_msb[midi_ch] = value;
    g_midi_nrpn_selected[midi_ch] = 1;
  } else if (number == 98) {
    g_midi_nrpn_lsb[midi_ch] = value;
    g_midi_nrpn_selected[midi_ch] = 1;
  } else if (number == 101 || number == 100) {
    g_midi_nrpn_selected[midi_ch] = 0;
  } else if (number == 6 && g_midi_nrpn_selected[midi_ch]) {
    // An MSB below the base, as another device's NRPN, is ignored (set_midi_nrpn_value ignores one
    // past the last category)
    if (g_midi_nrpn_msb[midi_ch] == SPMS1_NRPN_SYSTEM_MSB) {
      handle_midi_nrpn_system(midi_ch, g_midi_nrpn_lsb[midi_ch], value);
    } else if (g_midi_nrpn_msb[midi_ch] >= SPMS1_NRPN_MSB_BASE) {
      set_midi_nrpn_value(midi_ch, (((int32_t)g_midi_nrpn_msb[midi_ch] - SPMS1_NRPN_MSB_BASE) << 7) | g_midi_nrpn_lsb[midi_ch], value);
    }
  }
}

// ---- SysEx ----
//
// A part of the patch in one message, for the hosts and editors that send SysEx: the same NRPN
// entries as CC 99, 98 and 6 write, a value a byte, a third or less of the bytes. A message:
//   F0 7D 53 31     the non-commercial ID, and "S1"
//   ch              the 0-based MIDI channel, 0-15
//   01              the command: NRPN values
//   h0 h1 h2 h3 h4  SPMS1_PATCH_SPEC_HASH, 7 bits a byte, the lowest first
//   category        the NRPN category, 0-4 (MSB 112-116)
//   entry           the first entry (LSB), 0-127
//   values...       the values, the first entry's and each next one's, to 127 at most
//   F7
// The values are written as the NRPNs would be, one after another, the run order's included. A
// message is taken whole or not at all: one with another hash, for a sketch numbered otherwise,
// one that runs past its category, and one cut short are ignored. The MIDI library the sketch
// uses takes a SysEx of 128 bytes at most, F0 and F7 included, so 114 values at most a message.
// Command 02, the name of the patch: F0 7D 53 31, ch, 02, the hash as above, and the name, 0-32
// bytes of printable ASCII (20-7E), and F7; it replaces the name, which a Save keeps (none for 0).
#define SPMS1_SYSEX_HEADER     (13)
#define SPMS1_SYSEX_NAME_HEADER (11)
#define SPMS1_SYSEX_SIZE_MAX   (128)
#define SPMS1_SYSEX_CMD_NRPN   (1)
#define SPMS1_SYSEX_CMD_NAME   (2)

static void spms1_handle_sysex_name(const uint8_t* data, uint32_t size) {
  uint8_t midi_ch = data[4];
  uint32_t hash = (uint32_t)data[6] | ((uint32_t)data[7] << 7) | ((uint32_t)data[8] << 14) |
                  ((uint32_t)data[9] << 21) | ((uint32_t)data[10] << 28);
  uint32_t count = size - 1 - SPMS1_SYSEX_NAME_HEADER;
  if (midi_ch >= 16 || hash != SPMS1_PATCH_SPEC_HASH || count > SPMS1_PATCH_NAME_SIZE) {
    return;
  }
  for (uint32_t i = 0; i < count; ++i) {
    if (data[SPMS1_SYSEX_NAME_HEADER + i] < 0x20 || data[SPMS1_SYSEX_NAME_HEADER + i] > 0x7E) {
      return;
    }
  }
  for (uint32_t i = 0; i < SPMS1_PATCH_NAME_SIZE; ++i) {
    g_spms1_patch_name[midi_ch][i] = (i < count) ? data[SPMS1_SYSEX_NAME_HEADER + i] : 0;
  }
}

// The spec hash a SysEx carries, 7 bits a byte, the lowest first, for the handlers in Ruby.
SPMS1_RAM_FUNC int32_t get_patch_spec_hash_byte(int32_t i) {
  return (i < 0 || i >= 5) ? -1 : (int32_t)((SPMS1_PATCH_SPEC_HASH >> (7 * i)) & 0x7F);
}

// A byte of the name, for the handlers in Ruby (spms1_control.rb).
SPMS1_RAM_FUNC void set_midi_patch_name(uint8_t midi_ch, int32_t i, uint8_t c) {
  if (midi_ch >= 16 || i < 0 || i >= SPMS1_PATCH_NAME_SIZE) {
    return;
  }
  g_spms1_patch_name[midi_ch][i] = c;
}

// The rest of Host, the C functions the handlers in Ruby call (see spms1_control.rb), by the names
// they call them. The SysEx being handled, as Host.get_sysex_byte gives it (0 past its end).
const uint8_t* g_spms1_control_sysex = 0;
uint32_t g_spms1_control_sysex_size = 0;

int32_t get_sysex_byte(int32_t i) {
  return (g_spms1_control_sysex && i >= 0 && (uint32_t)i < g_spms1_control_sysex_size) ? g_spms1_control_sysex[i] : 0;
}

int32_t get_nrpn_size(void) {
  return SPMS1_NRPN_SIZE;
}

void request_midi_dump(uint8_t midi_ch) {
  spms1_request_dump(midi_ch);
}

// The handlers in Ruby, in place of the C below, for the hosts that define SPMS1_CONTROL_MRUBYC
// (mruby/c runs them, in spms1_control.c) or SPMS1_CONTROL_QUEUE (the synth runs them, compiled by
// Spinel; see the end of this file): each message is handed over whole, a channel message as its
// status and data bytes (Pitch Bend's two as they come, 14-bit), a SysEx as itself. mruby/c handles
// it before the call returns, as the C does; the synth, at the start of its next buffer.
#if defined(SPMS1_CONTROL_MRUBYC)
void spms1_control_message(uint8_t status, uint8_t data_1, uint8_t data_2);
void spms1_control_sysex(const uint8_t* data, uint32_t size);
#define SPMS1_CONTROL_TAKES(call) do { call; return; } while (0)
#else
#define SPMS1_CONTROL_TAKES(call) do { } while (0)
#endif

void spms1_handle_sysex(const uint8_t* data, uint32_t size) {
  SPMS1_CONTROL_TAKES(spms1_control_sysex(data, size));
  if (size >= SPMS1_SYSEX_NAME_HEADER + 1 && data[0] == 0xF0 && data[size - 1] == 0xF7 &&
      data[1] == 0x7D && data[2] == 0x53 && data[3] == 0x31 && data[5] == SPMS1_SYSEX_CMD_NAME) {
    spms1_handle_sysex_name(data, size);
    return;
  }
  if (size < SPMS1_SYSEX_HEADER + 1 || data[0] != 0xF0 || data[size - 1] != 0xF7 ||
      data[1] != 0x7D || data[2] != 0x53 || data[3] != 0x31) {
    return;
  }

  uint8_t midi_ch = data[4];
  uint32_t hash = (uint32_t)data[6] | ((uint32_t)data[7] << 7) | ((uint32_t)data[8] << 14) |
                  ((uint32_t)data[9] << 21) | ((uint32_t)data[10] << 28);
  uint32_t category = data[11];
  uint32_t entry = data[12];
  uint32_t count = size - 1 - SPMS1_SYSEX_HEADER;
  if (midi_ch >= 16 || data[5] != SPMS1_SYSEX_CMD_NRPN || hash != SPMS1_PATCH_SPEC_HASH ||
      category >= SPMS1_NRPN_SIZE / 128 || entry + count > 128) {
    return;
  }
  for (uint32_t i = 0; i < count; ++i) {
    if (data[SPMS1_SYSEX_HEADER + i] >= 0x80) {
      return;
    }
  }

  for (uint32_t i = 0; i < count; ++i) {
    set_midi_nrpn_value(midi_ch, (int32_t)((category << 7) + entry + i), data[SPMS1_SYSEX_HEADER + i]);
  }
}

void spms1_handle_program_change(uint8_t midi_ch, uint8_t program) {
  SPMS1_CONTROL_TAKES(spms1_control_message(0xC0 | (midi_ch & 0x0F), program & 0x7F, 0));
  request_midi_program(midi_ch, program);
}

// The handlers, by 0-based channel. A note on remembers the note it takes over from, if that one
// is still held, and a note off of the note sounding brings the remembered one back with the gate
// left open (legato), or closes the gate if there is none. A note off of the remembered note only
// forgets it, and one for any other pitch is ignored. A note on at velocity 0 is a note off, as the
// MIDI library the sketch uses treats it.
void spms1_handle_note_off(uint8_t midi_ch, uint8_t pitch) {
  SPMS1_CONTROL_TAKES(spms1_control_message(0x80 | (midi_ch & 0x0F), pitch & 0x7F, 0));
  if (midi_ch >= 16) {
    return;
  }

  if (pitch == g_midi_note_on_pitch[midi_ch]) {
    if (g_midi_note_prev_pitch[midi_ch] != SPMS1_NO_NOTE) {
      set_midi_note_on_pitch(midi_ch, g_midi_note_prev_pitch[midi_ch]);
      g_midi_note_prev_pitch[midi_ch] = SPMS1_NO_NOTE;
    } else {
      set_midi_note_on_state(midi_ch, 0);
    }
  } else if (pitch == g_midi_note_prev_pitch[midi_ch]) {
    g_midi_note_prev_pitch[midi_ch] = SPMS1_NO_NOTE;
  }
}

void spms1_handle_note_on(uint8_t midi_ch, uint8_t pitch, uint8_t velocity) {
  SPMS1_CONTROL_TAKES(spms1_control_message(0x90 | (midi_ch & 0x0F), pitch & 0x7F, velocity & 0x7F));
  if (velocity == 0) {
    spms1_handle_note_off(midi_ch, pitch);
    return;
  }

  if (midi_ch >= 16) {
    return;
  }

  // The same note again keeps what is remembered.
  if (!g_midi_note_on_state[midi_ch]) {
    g_midi_note_prev_pitch[midi_ch] = SPMS1_NO_NOTE;
  } else if (pitch != g_midi_note_on_pitch[midi_ch]) {
    g_midi_note_prev_pitch[midi_ch] = g_midi_note_on_pitch[midi_ch];
  }

  set_midi_note_on_pitch(midi_ch, pitch);
  set_midi_note_on_state(midi_ch, 1);
}

// The Channel Mode messages, CC 120 to 127, which are not controls and are not stored as CC values.
// All Sound Off (120), All Notes Off (123) and Omni Off, Omni On, Mono On and Poly On (124 to 127),
// which end every note as All Notes Off does, close the gate and forget the remembered note, as a
// note off of every note would: the envelopes release as they do at a note off, as a modular
// synth's do when its gate closes, and nothing is cut short. Reset All Controllers (121) centers
// Pitch Bend, sets the Modulation Wheel (CC 1) to 0 and leaves no NRPN selected, and leaves every
// other CC as it is, the parameters among them. Local Control (122) has no keyboard here to act on.
void spms1_handle_channel_mode(uint8_t midi_ch, uint8_t number) {
  if (midi_ch >= 16) {
    return;
  }

  if (number == 121) {
    set_midi_pitch_bend(midi_ch, 0);
    set_midi_cc_value(midi_ch, 1, 0);
    g_midi_nrpn_selected[midi_ch] = 0;
  } else if (number != 122) {
    g_midi_note_prev_pitch[midi_ch] = SPMS1_NO_NOTE;
    set_midi_note_on_state(midi_ch, 0);
  }
}

void spms1_handle_control_change(uint8_t midi_ch, uint8_t number, uint8_t value) {
  SPMS1_CONTROL_TAKES(spms1_control_message(0xB0 | (midi_ch & 0x0F), number & 0x7F, value & 0x7F));
  if (number >= 120) {
    spms1_handle_channel_mode(midi_ch, number);
    return;
  }
  set_midi_cc_value(midi_ch, number, value);
  handle_midi_nrpn_cc(midi_ch, number, value);
}

// bend: signed, -8192 to 8191
void spms1_handle_pitch_bend(uint8_t midi_ch, int32_t bend) {
  SPMS1_CONTROL_TAKES(spms1_control_message(0xE0 | (midi_ch & 0x0F), (bend + 8192) & 0x7F, ((bend + 8192) >> 7) & 0x7F));
  set_midi_pitch_bend(midi_ch, bend);
}

// One whole channel message, for the hosts that have no MIDI library to parse it.
static inline void spms1_handle_midi_message(uint8_t status, uint8_t data_1, uint8_t data_2) {
  uint8_t midi_ch = status & 0x0F;
  switch (status & 0xF0) {
  case 0x80:
    spms1_handle_note_off(midi_ch, data_1);
    break;
  case 0x90:
    spms1_handle_note_on(midi_ch, data_1, data_2);
    break;
  case 0xB0:
    spms1_handle_control_change(midi_ch, data_1, data_2);
    break;
  case 0xC0:
    spms1_handle_program_change(midi_ch, data_1);
    break;
  case 0xE0:
    spms1_handle_pitch_bend(midi_ch, ((((int32_t)data_2) << 7) | data_1) - 8192);
    break;
  }
}

// A byte stream, for the hosts that get raw bytes: running status is resolved here, several
// messages may come in a row, and real-time bytes may arrive anywhere and are skipped. A SysEx is
// kept until its F7, and one longer than the MIDI library takes is skipped as it would be.
static inline void spms1_midi_parse_byte(uint8_t b) {
  static uint8_t  s_status = 0;
  static uint8_t  s_data[2] = {0, 0};
  static int      s_count = 0;
  static uint8_t  s_sysex[SPMS1_SYSEX_SIZE_MAX];
  static uint32_t s_sysex_size = 0;  // 0 while no SysEx is being kept

  if (b >= 0xF8) {
    return;
  } else if (b == 0xF7 && s_sysex_size > 0) {
    if (s_sysex_size < SPMS1_SYSEX_SIZE_MAX) {
      s_sysex[s_sysex_size++] = b;
      spms1_handle_sysex(s_sysex, s_sysex_size);
    }
    s_sysex_size = 0;
  } else if (b >= 0x80) {
    s_sysex_size = 0;
    if (b == 0xF0) {
      s_sysex[s_sysex_size++] = b;
    }
    s_status = (b < 0xF0) ? b : 0;
    s_count = 0;
  } else if (s_sysex_size > 0) {
    if (s_sysex_size < SPMS1_SYSEX_SIZE_MAX) {
      s_sysex[s_sysex_size] = b;
    }
    ++s_sysex_size;
  } else if (s_status) {
    int length = ((s_status & 0xE0) == 0xC0) ? 1 : 2;
    s_data[s_count++] = b;
    if (s_count == length) {
      spms1_handle_midi_message(s_status, s_data[0], (length == 2) ? s_data[1] : 0);
      s_count = 0;
    }
  }
}

// The MIDI on its way to the synth, for the hosts that define SPMS1_MIDI_QUEUE: raw bytes, as they come
// in, in a queue for each port they come from (0 .. SPMS1_MIDI_PORTS - 1). The host needs to know
// nothing else of MIDI:
//   spms1_midi_writable(port)    how many bytes fit now
//   spms1_midi_write(port, byte) 1, or 0 if the queue is full and the byte is not taken
// The synth takes them at the start of each buffer (Host.receive_midi_byte), a byte of each port in turn, so
// that one with much waiting does not hold up the others, and merges the ports by the message, as
// each has a parser of its own (spms1_midi_parser.rb, in Ruby, compiled by Spinel). For each port, one thread or
// core writes, and the synth's reads: each index is written by one side only, after the bytes it covers.
#if defined(SPMS1_MIDI_QUEUE)
#define SPMS1_MIDI_PORT_USB       (0)  // or the only one of a host
#define SPMS1_MIDI_PORT_UART      (1)
#define SPMS1_MIDI_PORT_SEQUENCER (2)
#define SPMS1_MIDI_PORTS          (3)
#if !defined(SPMS1_MIDI_QUEUE_SIZE)
#define SPMS1_MIDI_QUEUE_SIZE (1024)  // a power of 2
#endif
static uint8_t  s_spms1_midi_queue[SPMS1_MIDI_PORTS][SPMS1_MIDI_QUEUE_SIZE];
static uint32_t s_spms1_midi_queue_written[SPMS1_MIDI_PORTS] = {0};  // these run on, and wrap at 2^32
static uint32_t s_spms1_midi_queue_read[SPMS1_MIDI_PORTS] = {0};
static uint32_t s_spms1_midi_queue_port = 0;  // the one to take a byte from next
uint32_t g_spms1_midi_queue_max = 0;  // the most bytes waiting in one, for Debug Print, which clears it
uint8_t  g_spms1_midi_rx_port = 0;    // of the byte being handled, for Dump: 1 << port

static inline uint32_t spms1_midi_writable(uint8_t port) {
  return SPMS1_MIDI_QUEUE_SIZE - (s_spms1_midi_queue_written[port] - __atomic_load_n(&s_spms1_midi_queue_read[port], __ATOMIC_ACQUIRE));
}

static inline int spms1_midi_write(uint8_t port, uint8_t b) {
  if (port >= SPMS1_MIDI_PORTS) {
    return 0;
  }
  uint32_t writable = spms1_midi_writable(port);
  if (writable == 0) {
    return 0;
  }
  uint32_t written = s_spms1_midi_queue_written[port];
  s_spms1_midi_queue[port][written % SPMS1_MIDI_QUEUE_SIZE] = b;
  __atomic_store_n(&s_spms1_midi_queue_written[port], written + 1, __ATOMIC_RELEASE);
  if (SPMS1_MIDI_QUEUE_SIZE - writable + 1 > g_spms1_midi_queue_max) {
    g_spms1_midi_queue_max = SPMS1_MIDI_QUEUE_SIZE - writable + 1;
  }
  return 1;
}

// The next byte, with its port above it, or -1.
SPMS1_RAM_FUNC int32_t receive_midi_byte(void) {
  uint32_t port = s_spms1_midi_queue_port;
  for (uint32_t i = 0; i < SPMS1_MIDI_PORTS; ++i) {
    uint32_t next = (port + 1 < SPMS1_MIDI_PORTS) ? port + 1 : 0;
    uint32_t read = s_spms1_midi_queue_read[port];
    if (read != __atomic_load_n(&s_spms1_midi_queue_written[port], __ATOMIC_ACQUIRE)) {
      int32_t b = s_spms1_midi_queue[port][read % SPMS1_MIDI_QUEUE_SIZE];
      __atomic_store_n(&s_spms1_midi_queue_read[port], read + 1, __ATOMIC_RELEASE);
      g_spms1_midi_rx_port = (uint8_t)(1 << port);
      s_spms1_midi_queue_port = next;
      return (int32_t)(port << 8) | b;
    }
    port = next;
  }
  return -1;
}
#else
SPMS1_RAM_FUNC int32_t receive_midi_byte(void) {
  return -1;
}
#endif

#endif  // SPMS1_MIDI_STATE_H
