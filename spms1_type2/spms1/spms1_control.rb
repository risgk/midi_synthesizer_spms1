# MIDI Synthesizer SPMS-1 (type-2): the MIDI handlers, in Ruby
#
# The synth reads the MIDI state from tables in C (spms1_midi_state.h); these handlers fill them:
# Note On and Off (with the one-note legato), Control Change (the NRPNs and
# the Channel Mode among them), Program Change, Pitch Bend, and the SysEx of NRPN values and of the
# name. The tables, and the work on whole patches (Reset, Save, Load, the flash), stay in C, which
# Host calls: its methods are C functions of the same names.
#
# Spinel compiles them with the synth (spms1_main.rb requires them), on the device and in the
# simulators and SPMS-1 Web alike, and they run in the synth's own time: midi_receive
# (spms1_midi_parser.rb) takes the bytes the host has queued, at the start of each buffer. Host is
# declared by spms1_control_host.rb.

NO_NOTE = 255

NRPN_MSB_BASE   = 112
NRPN_SYSTEM_MSB = 117
NRPN_SIZE       = Host.get_nrpn_size  # categories 0-4, 128 entries each

SYSTEM_MUTE    = 0
SYSTEM_RESET   = 1
SYSTEM_SAVE    = 2
SYSTEM_LOAD    = 3
SYSTEM_PROGRAM = 4
SYSTEM_CLEAR   = 5
SYSTEM_DUMP    = 6
PROGRAMS       = 8
PROGRAMS_ALL   = 16

SYSEX_HEADER      = 13
SYSEX_NAME_HEADER = 11
SYSEX_CMD_NRPN    = 1
SYSEX_CMD_NAME    = 2
SYSEX_CMD_EDITOR  = 3
NAME_SIZE         = 32

# By channel: the note held before the one sounding, NO_NOTE for none; the NRPN selected by CC 99
# and 98, and whether one is (until an RPN); and the program the next Save, Load or Clear acts on.
PREV_PITCH     = Array.new(16, NO_NOTE)
NRPN_MSB       = Array.new(16, 0)
NRPN_LSB       = Array.new(16, 0)
NRPN_SELECTED  = Array.new(16, false)
PROGRAM_TARGET = Array.new(16, 0)

def midi_handle(status, data_1, data_2)
  ch = status & 0x0F
  kind = status & 0xF0
  if kind == 0x80
    midi_note_off(ch, data_1)
  elsif kind == 0x90
    if data_2 == 0
      midi_note_off(ch, data_1)
    else
      midi_note_on(ch, data_1)
    end
  elsif kind == 0xB0
    midi_control_change(ch, data_1, data_2)
  elsif kind == 0xC0
    Host.request_midi_program(ch, data_1) if data_1 < PROGRAMS_ALL
  elsif kind == 0xE0
    Host.set_midi_pitch_bend(ch, ((data_2 << 7) | data_1) - 8192)
  end
end

# A note on remembers the note it takes over from, if that one is still held; a note off of the
# note sounding brings the remembered one back with the gate left open (legato), or closes the
# gate if there is none; one of the remembered note only forgets it.
def midi_note_on(ch, pitch)
  if Host.get_midi_note_on_state(ch) == 0
    PREV_PITCH[ch] = NO_NOTE
  elsif pitch != Host.get_midi_note_on_pitch(ch)
    PREV_PITCH[ch] = Host.get_midi_note_on_pitch(ch)
  end
  Host.set_midi_note_on_pitch(ch, pitch)
  Host.set_midi_note_on_state(ch, 1)
end

def midi_note_off(ch, pitch)
  if pitch == Host.get_midi_note_on_pitch(ch)
    if PREV_PITCH[ch] != NO_NOTE
      Host.set_midi_note_on_pitch(ch, PREV_PITCH[ch])
      PREV_PITCH[ch] = NO_NOTE
    else
      Host.set_midi_note_on_state(ch, 0)
    end
  elsif pitch == PREV_PITCH[ch]
    PREV_PITCH[ch] = NO_NOTE
  end
end

# CC 99 and 98 select an NRPN, in either order, and CC 6 writes it; CC 101 and 100 select an RPN,
# which no CC 6 after them writes. Every CC is kept as a CC value as well, but the Channel Mode.
def midi_control_change(ch, number, value)
  if number >= 120
    midi_channel_mode(ch, number)
    return
  end
  Host.set_midi_cc_value(ch, number, value)
  if number == 99
    NRPN_MSB[ch] = value
    NRPN_SELECTED[ch] = true
  elsif number == 98
    NRPN_LSB[ch] = value
    NRPN_SELECTED[ch] = true
  elsif number == 101 || number == 100
    NRPN_SELECTED[ch] = false
  elsif number == 6 && NRPN_SELECTED[ch]
    msb = NRPN_MSB[ch]
    if msb == NRPN_SYSTEM_MSB
      midi_system_entry(ch, NRPN_LSB[ch], value)
    elsif msb >= NRPN_MSB_BASE
      Host.set_midi_nrpn_value(ch, ((msb - NRPN_MSB_BASE) << 7) | NRPN_LSB[ch], value)
    end
  end
end

# Reset All Controllers (121) centers Pitch Bend, sets the Modulation Wheel to 0 and leaves no
# NRPN selected; Local Control (122) does nothing; the others end the note.
def midi_channel_mode(ch, number)
  if number == 121
    Host.set_midi_pitch_bend(ch, 0)
    Host.set_midi_cc_value(ch, 1, 0)
    NRPN_SELECTED[ch] = false
  elsif number != 122
    PREV_PITCH[ch] = NO_NOTE
    Host.set_midi_note_on_state(ch, 0)
  end
end

# The system entries (MSB 117): Save, Load and Clear only while Mute is on, and each acts on the
# program the Program entry gave, #0 again after it.
def midi_system_entry(ch, lsb, value)
  on = value >= 64
  muted = Host.get_midi_mute(ch) != 0
  if lsb == SYSTEM_MUTE
    Host.set_midi_mute(ch, on ? 1 : 0)
  elsif lsb == SYSTEM_RESET && on
    Host.reset_midi_patch(ch)
    MIDI_RX.hold = HOLD_BUFFERS
  elsif lsb == SYSTEM_SAVE && on && muted
    Host.save_midi_patch(ch, PROGRAM_TARGET[ch])
    MIDI_RX.hold = HOLD_BUFFERS
    PROGRAM_TARGET[ch] = 0
  elsif lsb == SYSTEM_LOAD && on && muted
    Host.load_midi_patch(ch, PROGRAM_TARGET[ch])
    MIDI_RX.hold = HOLD_BUFFERS
    PROGRAM_TARGET[ch] = 0
  elsif lsb == SYSTEM_PROGRAM && value < PROGRAMS
    PROGRAM_TARGET[ch] = value
  elsif lsb == SYSTEM_CLEAR && on && muted
    Host.clear_midi_program(ch, PROGRAM_TARGET[ch])
    MIDI_RX.hold = HOLD_BUFFERS
    PROGRAM_TARGET[ch] = 0
  elsif lsb == SYSTEM_DUMP && on
    Host.request_midi_dump(ch)
  end
end

# The SysEx, F0 and F7 included, in MIDI_RX_SYSEX from base: F0 7D 53 31, the channel, the command,
# the spec hash in 5 bytes, and then for NRPN values (01) the category, the first entry and the
# values, or for the name (02) its bytes. A message is taken whole or not at all; its bytes but F0
# and F7 are below 0x80, as the parser ends it at any other.
def midi_sysex(base, size)
  bytes = MIDI_RX_SYSEX
  return if size < SYSEX_NAME_HEADER + 1
  return if bytes[base + 1] != 0x7D || bytes[base + 2] != 0x53 || bytes[base + 3] != 0x31
  ch = bytes[base + 4]
  return if ch >= 16
  i = 0
  while i < 5
    return if bytes[base + 6 + i] != Host.get_patch_spec_hash_byte(i)
    i += 1
  end
  command = bytes[base + 5]
  if command == SYSEX_CMD_NAME
    midi_sysex_name(ch, base + SYSEX_NAME_HEADER, size - 1 - SYSEX_NAME_HEADER)
  elsif command == SYSEX_CMD_NRPN && size >= SYSEX_HEADER + 1
    midi_sysex_nrpn(ch, bytes[base + 11], bytes[base + 12], base + SYSEX_HEADER, size - 1 - SYSEX_HEADER)
  elsif command == SYSEX_CMD_EDITOR
    midi_sysex_editor(ch, base + SYSEX_NAME_HEADER, size - 1 - SYSEX_NAME_HEADER)
  end
end

def midi_sysex_name(ch, from, count)
  bytes = MIDI_RX_SYSEX
  return if count > NAME_SIZE
  i = 0
  while i < count
    c = bytes[from + i]
    return if c < 0x20 || c > 0x7E
    i += 1
  end
  i = 0
  while i < NAME_SIZE
    Host.set_midi_patch_name(ch, i, i < count ? bytes[from + i] : 0)
    i += 1
  end
end

# The values are written by midi_receive, some a buffer, before it takes any more bytes.
def midi_sysex_nrpn(ch, category, entry, from, count)
  return if category >= NRPN_SIZE / 128 || entry + count > 128
  rx = MIDI_RX
  rx.values_ch = ch
  rx.values_nrpn = (category << 7) + entry
  rx.values_from = from
  rx.values_left = count
  rx.values_editor = false
end

# The editor's data, which the synth only keeps: as many bytes as a SysEx has room for, written a part a
# buffer as the NRPN values are.
def midi_sysex_editor(ch, from, count)
  rx = MIDI_RX
  Host.set_midi_editor_size(ch, count)
  rx.values_ch = ch
  rx.values_nrpn = 0
  rx.values_from = from
  rx.values_left = count
  rx.values_editor = true
end
