/*
 * MIDI Synthesizer SPMS-1 (type-2): Dump (NRPN 117/6, see spms1_midi_state.h), the patch of a channel
 * sent back as MIDI, to the port that asked for it
 *
 * Included after spms1_midi_state.h, by the host that sends it (SPMS1_DUMP_PROVIDED): the synth
 * asks for it (spms1_request_dump, on core 1), and spms1_midi_read (spms1_synth.h, on core 0) gives it a
 * part a call. One asked while one is being sent is ignored.
 */
#ifndef SPMS1_MIDI_DUMP_H
#define SPMS1_MIDI_DUMP_H

static volatile uint8_t s_spms1_dump_port = SPMS1_MIDI_PORTS;  // SPMS1_MIDI_PORTS while none is being sent
static uint8_t s_spms1_dump_ch = 0;

void spms1_request_dump(uint8_t midi_ch) {
  if (__atomic_load_n(&s_spms1_dump_port, __ATOMIC_ACQUIRE) != SPMS1_MIDI_PORTS || midi_ch >= 16) {
    return;
  }
  s_spms1_dump_ch = midi_ch;
  __atomic_store_n(&s_spms1_dump_port, g_spms1_midi_rx_port, __ATOMIC_RELEASE);
}

// The parts of a Dump, a part a call: the run order (32 slots), the other entries of the patch
// (g_spms1_patch_entries), each as NRPN (CC 99 only when the category changes, CC 98 and CC 6), then
// the values of the CCs that the controls have, a CC each, then the name, a SysEx, and the editor's data, if
// any, another.
#define SPMS1_DUMP_RUN_ORDER (SPMS1_RUN_ORDER_SIZE)
#define SPMS1_DUMP_ENTRIES   (SPMS1_DUMP_RUN_ORDER + (int32_t)(sizeof(g_spms1_patch_entries) / sizeof(g_spms1_patch_entries[0])))
#define SPMS1_DUMP_CCS       (SPMS1_DUMP_ENTRIES + 128)

static void spms1_dump_cc(uint8_t** p, uint8_t ch, uint8_t number, uint8_t value) {
  *(*p)++ = (uint8_t)(0xB0 | ch);
  *(*p)++ = number;
  *(*p)++ = value;
}

uint32_t spms1_midi_read(uint8_t port, uint8_t* data, uint32_t size) {
  static int32_t s_part = 0;
  static uint8_t s_msb = 0xFF;
  static uint8_t s_order[SPMS1_RUN_ORDER_SIZE];
  static uint8_t s_ccs_sent[128 / 8];
  if (port >= SPMS1_MIDI_PORTS || __atomic_load_n(&s_spms1_dump_port, __ATOMIC_ACQUIRE) != port || size < SPMS1_MIDI_READ_SIZE) {
    return 0;
  }
  const uint8_t ch = s_spms1_dump_ch;
  uint8_t* p = data;

  if (s_part == 0) {
    // The run order slots never written (0) first, and then the others in the order they were written
    uint32_t n = 0;
    for (int32_t slot = 0; slot < SPMS1_RUN_ORDER_SIZE; ++slot) {
      if (g_midi_run_order_written[ch][slot] == 0) {
        s_order[n++] = (uint8_t)slot;
      }
    }
    uint32_t last = 0;
    while (n < SPMS1_RUN_ORDER_SIZE) {
      uint32_t next = UINT32_MAX;
      int32_t next_slot = -1;
      for (int32_t slot = 0; slot < SPMS1_RUN_ORDER_SIZE; ++slot) {
        uint32_t written = g_midi_run_order_written[ch][slot];
        if (written > last && written < next) {
          next = written;
          next_slot = slot;
        }
      }
      if (next_slot < 0) {
        break;
      }
      s_order[n++] = (uint8_t)next_slot;
      last = next;
    }
    s_msb = 0xFF;
    for (uint32_t i = 0; i < sizeof(s_ccs_sent); ++i) {
      s_ccs_sent[i] = 0;
    }
  }

  if (s_part < SPMS1_DUMP_ENTRIES) {
    int32_t nrpn = (s_part < SPMS1_DUMP_RUN_ORDER) ? s_order[s_part] : g_spms1_patch_entries[s_part - SPMS1_DUMP_RUN_ORDER];
    uint8_t msb = (uint8_t)(SPMS1_NRPN_MSB_BASE + (nrpn >> 7));
    if (msb != s_msb) {
      spms1_dump_cc(&p, ch, 99, msb);
      s_msb = msb;
    }
    spms1_dump_cc(&p, ch, 98, (uint8_t)(nrpn & 0x7F));
    spms1_dump_cc(&p, ch, 6, g_midi_nrpn_values[ch][nrpn]);
    ++s_part;
    return (uint32_t)(p - data);
  }

  // The CCs of the controls (category 3), each once, but those of the NRPN and the Channel Mode
  while (s_part < SPMS1_DUMP_CCS) {
    int32_t i = s_part - SPMS1_DUMP_ENTRIES;
    ++s_part;
    if (i >= 128) {
      break;
    }
    uint8_t cc = g_midi_nrpn_values[ch][384 + i];
    if (cc == 0 || cc >= 120 || cc == 6 || cc == 38 || cc == 98 || cc == 99 || cc == 100 || cc == 101 ||
        (s_ccs_sent[cc >> 3] & (1 << (cc & 7)))) {
      continue;
    }
    s_ccs_sent[cc >> 3] |= (uint8_t)(1 << (cc & 7));
    spms1_dump_cc(&p, ch, cc, g_midi_cc_values[ch][cc]);
    return (uint32_t)(p - data);
  }

  // The name, as the SysEx of command 02, and then the editor's data, of command 03 (see spms1_midi_state.h)
  const bool is_name = (s_part == SPMS1_DUMP_CCS);
  uint8_t header[SPMS1_SYSEX_NAME_HEADER] = {
    0xF0, 0x7D, 0x53, 0x31, ch, (uint8_t)(is_name ? SPMS1_SYSEX_CMD_NAME : SPMS1_SYSEX_CMD_EDITOR),
    (uint8_t)(SPMS1_PATCH_SPEC_HASH & 0x7F), (uint8_t)((SPMS1_PATCH_SPEC_HASH >> 7) & 0x7F),
    (uint8_t)((SPMS1_PATCH_SPEC_HASH >> 14) & 0x7F), (uint8_t)((SPMS1_PATCH_SPEC_HASH >> 21) & 0x7F),
    (uint8_t)((SPMS1_PATCH_SPEC_HASH >> 28) & 0x7F),
  };
  for (uint32_t i = 0; i < SPMS1_SYSEX_NAME_HEADER; ++i) {
    *p++ = header[i];
  }
  if (is_name) {
    for (uint32_t i = 0; i < SPMS1_PATCH_NAME_SIZE; ++i) {
      uint8_t c = g_spms1_patch_name[ch][i];
      if (c < 0x20 || c > 0x7E) {
        break;
      }
      *p++ = c;
    }
  } else {
    for (uint32_t i = 0; i < g_spms1_editor_size[ch]; ++i) {
      *p++ = g_spms1_editor_data[ch][i] & 0x7F;
    }
  }
  *p++ = 0xF7;

  if (is_name && g_spms1_editor_size[ch] > 0) {
    ++s_part;
    return (uint32_t)(p - data);
  }
  s_part = 0;
  __atomic_store_n(&s_spms1_dump_port, SPMS1_MIDI_PORTS, __ATOMIC_RELEASE);
  return (uint32_t)(p - data);
}

#endif  // SPMS1_MIDI_DUMP_H
