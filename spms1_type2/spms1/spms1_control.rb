# MIDI Synthesizer SPMS-1 (type-2): the MIDI handlers, in Ruby
#
# The synth reads the MIDI state from tables in C (spms1_midi_state.h); these handlers fill them, as
# the C handlers there do: Note On and Off (with the one-note legato), Control Change (the NRPNs and
# the Channel Mode among them), Program Change, Pitch Bend, and the SysEx of NRPN values and of the
# name. The tables, and the work on whole patches (Reset, Save, Load, the flash), stay in C, which
# Host calls: its methods are C functions of the same names.
#
# One file, run two ways. On the device, and in sim_spinel and sim_render, mruby/c runs it on core
# 0 (the MIDI thread), with spms1_control_loop.rb, compiled by mrbc into spms1_control_bytecode.c
# (see control_gen.sh), and Host is defined in C (spms1_control.c). In SPMS-1 Web, Spinel compiles it
# with the synth (spms1_main.rb requires it, and Host is declared by spms1_control_host.rb), and the
# synth calls midi_receive at the start of each buffer. midi_receive takes the messages the host has
# until it has none: mruby/c's host hands one over at a time and stops the VM in Host.receive_midi_message
# when it is taken, and SPMS-1 Web's has a queue; on the device the synth's call finds none.
#
# The constants and the handlers are at the top level, not in a module: mruby/c looks a constant
# up from a module's method by its nested name, made and searched as a string each time, and from a
# method of the top level straight in the table, which takes each message about 30% less.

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
NAME_SIZE         = 32

# By channel: the note held before the one sounding, NO_NOTE for none; the NRPN selected by CC 99
# and 98, and whether one is (until an RPN); and the program the next Save, Load or Clear acts on.
PREV_PITCH     = Array.new(16, NO_NOTE)
NRPN_MSB       = Array.new(16, 0)
NRPN_LSB       = Array.new(16, 0)
NRPN_SELECTED  = Array.new(16, false)
PROGRAM_TARGET = Array.new(16, 0)

def midi_handle(message)
  status = message & 0xFF
  data_1 = (message >> 8) & 0x7F
  data_2 = (message >> 16) & 0x7F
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
  elsif status == 0xF0
    midi_sysex(message >> 8)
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
  elsif lsb == SYSTEM_SAVE && on && muted
    Host.save_midi_patch(ch, PROGRAM_TARGET[ch])
    PROGRAM_TARGET[ch] = 0
  elsif lsb == SYSTEM_LOAD && on && muted
    Host.load_midi_patch(ch, PROGRAM_TARGET[ch])
    PROGRAM_TARGET[ch] = 0
  elsif lsb == SYSTEM_PROGRAM && value < PROGRAMS
    PROGRAM_TARGET[ch] = value
  elsif lsb == SYSTEM_CLEAR && on && muted
    Host.clear_midi_program(ch, PROGRAM_TARGET[ch])
    PROGRAM_TARGET[ch] = 0
  elsif lsb == SYSTEM_DUMP && on
    Host.request_midi_dump(ch)
  end
end

# The SysEx, F0 and F7 included, read a byte at a time (Host.get_sysex_byte): F0 7D 53 31, the channel,
# the command, the spec hash in 5 bytes, and then for NRPN values (01) the category, the first
# entry and the values, or for the name (02) its bytes. A message is taken whole or not at all.
def midi_sysex(size)
  return if size < SYSEX_NAME_HEADER + 1
  return if Host.get_sysex_byte(0) != 0xF0 || Host.get_sysex_byte(size - 1) != 0xF7
  return if Host.get_sysex_byte(1) != 0x7D || Host.get_sysex_byte(2) != 0x53 || Host.get_sysex_byte(3) != 0x31
  ch = Host.get_sysex_byte(4)
  return if ch >= 16
  i = 0
  while i < 5
    return if Host.get_sysex_byte(6 + i) != Host.get_patch_spec_hash_byte(i)
    i += 1
  end
  command = Host.get_sysex_byte(5)
  if command == SYSEX_CMD_NAME
    midi_sysex_name(ch, size)
  elsif command == SYSEX_CMD_NRPN
    midi_sysex_nrpn(ch, size)
  end
end

def midi_sysex_name(ch, size)
  count = size - 1 - SYSEX_NAME_HEADER
  return if count > NAME_SIZE
  i = 0
  while i < count
    c = Host.get_sysex_byte(SYSEX_NAME_HEADER + i)
    return if c < 0x20 || c > 0x7E
    i += 1
  end
  i = 0
  while i < NAME_SIZE
    Host.set_midi_patch_name(ch, i, i < count ? Host.get_sysex_byte(SYSEX_NAME_HEADER + i) : 0)
    i += 1
  end
end

def midi_sysex_nrpn(ch, size)
  return if size < SYSEX_HEADER + 1
  category = Host.get_sysex_byte(11)
  entry = Host.get_sysex_byte(12)
  count = size - 1 - SYSEX_HEADER
  return if category >= NRPN_SIZE / 128 || entry + count > 128
  i = 0
  while i < count
    return if Host.get_sysex_byte(SYSEX_HEADER + i) >= 0x80
    i += 1
  end
  i = 0
  while i < count
    Host.set_midi_nrpn_value(ch, (category << 7) + entry + i, Host.get_sysex_byte(SYSEX_HEADER + i))
    i += 1
  end
end

# Every message the host has, until it has none (-1).
def midi_receive
  message = Host.receive_midi_message
  while message >= 0
    midi_handle(message)
    message = Host.receive_midi_message
  end
  nil
end
