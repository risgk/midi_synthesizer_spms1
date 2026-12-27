# MIDI Synthesizer SPMS-1 (type-2): the MIDI parser, in Ruby
#
# From the bytes the host queues (spms1_midi_write, spms1_midi_state.h) to the handlers (spms1_control.rb).
# Spinel compiles both with the synth, which calls midi_receive at the start of each buffer, so
# that the host, the device's core 0 for one, only passes on the bytes as they come.
#
# The synth's core has a deadline every buffer, so the work of one is bounded:
# - MIDI_BYTES_PER_BUFFER bytes at most (16 are 12,000 bytes a second, about four times a MIDI cable)
# - The values of a SysEx, SYSEX_VALUES_PER_BUFFER a buffer, with no byte taken until they are done
# - Work on a whole patch (Reset, Save, Load, Clear), more than a buffer has to spare: the ring of the audio
#   output absorbs one, and no byte is taken for HOLD_BUFFERS buffers after it, in which the synth
#   catches up
# The rest waits in the queue, in order, as all of it does while a Save is written to the flash, by core 0
# (Host.get_midi_storing): the code here and the patches read the flash.
MIDI_PORTS              = 3
MIDI_BYTES_PER_BUFFER   = 16
SYSEX_VALUES_PER_BUFFER = 16
SYSEX_SIZE_MAX          = 128
HOLD_BUFFERS            = 8

# By port: the running status, 0 for none; the first data byte of a message of two, -1 for none; and
# the SysEx being received, with its size so far, 0 for none (one longer than SYSEX_SIZE_MAX is skipped).
MIDI_RX_STATUS     = Array.new(MIDI_PORTS, 0)
MIDI_RX_DATA_1     = Array.new(MIDI_PORTS, -1)
MIDI_RX_SYSEX_SIZE = Array.new(MIDI_PORTS, 0)
MIDI_RX_SYSEX      = Array.new(MIDI_PORTS * SYSEX_SIZE_MAX, 0)

# The buffers left in which no byte is taken, and the values of a SysEx left to write.
class MidiRxState
  attr_accessor :hold, :values_left, :values_ch, :values_nrpn, :values_from, :values_editor

  def initialize
    @hold = 0
    @values_left = 0
    @values_ch = 0
    @values_nrpn = 0
    @values_from = 0
    @values_editor = false  # the editor's data, from byte values_nrpn, rather than NRPN values
  end
end
MIDI_RX = MidiRxState.new

def midi_receive
  return if Host.get_midi_storing != 0
  rx = MIDI_RX
  if rx.hold > 0
    rx.hold -= 1
    return
  end
  if rx.values_left > 0
    midi_write_sysex_values
    return
  end
  count = 0
  while count < MIDI_BYTES_PER_BUFFER && rx.hold == 0 && rx.values_left == 0
    byte = Host.receive_midi_byte
    return if byte < 0
    midi_parse_byte(byte >> 8, byte & 0xFF)
    count += 1
  end
  nil
end

def midi_write_sysex_values
  rx = MIDI_RX
  count = rx.values_left < SYSEX_VALUES_PER_BUFFER ? rx.values_left : SYSEX_VALUES_PER_BUFFER
  i = 0
  while i < count
    value = MIDI_RX_SYSEX[rx.values_from + i]
    if rx.values_editor
      Host.set_midi_editor_data(rx.values_ch, rx.values_nrpn + i, value)
    else
      Host.set_midi_nrpn_value(rx.values_ch, rx.values_nrpn + i, value)
    end
    i += 1
  end
  rx.values_nrpn += count
  rx.values_from += count
  rx.values_left -= count
end

# Real-time messages may come anywhere, and are skipped; any other status byte ends a SysEx, which
# is taken at its F7 only. System Common messages are skipped with their data, and end the running status.
def midi_parse_byte(port, byte)
  return if byte >= 0xF8
  size = MIDI_RX_SYSEX_SIZE[port]
  if byte < 0x80
    if size > 0
      MIDI_RX_SYSEX[port * SYSEX_SIZE_MAX + size] = byte if size < SYSEX_SIZE_MAX
      MIDI_RX_SYSEX_SIZE[port] = size + 1 if size <= SYSEX_SIZE_MAX
    else
      midi_parse_data(port, byte)
    end
    return
  end
  MIDI_RX_SYSEX_SIZE[port] = 0
  MIDI_RX_DATA_1[port] = -1
  MIDI_RX_STATUS[port] = byte < 0xF0 ? byte : 0
  if byte == 0xF0
    MIDI_RX_SYSEX[port * SYSEX_SIZE_MAX] = byte
    MIDI_RX_SYSEX_SIZE[port] = 1
  elsif byte == 0xF7 && size > 0 && size < SYSEX_SIZE_MAX
    MIDI_RX_SYSEX[port * SYSEX_SIZE_MAX + size] = byte
    midi_sysex(port * SYSEX_SIZE_MAX, size + 1)
  end
end

def midi_parse_data(port, byte)
  status = MIDI_RX_STATUS[port]
  return if status == 0
  if (status & 0xE0) == 0xC0
    midi_handle(status, byte, 0)
  elsif MIDI_RX_DATA_1[port] < 0
    MIDI_RX_DATA_1[port] = byte
  else
    data_1 = MIDI_RX_DATA_1[port]
    MIDI_RX_DATA_1[port] = -1
    midi_handle(status, data_1, byte)
  end
end
