# MIDI Synthesizer SPMS-1 (type-2): a phrase, in Ruby, played by mruby/c or mruby beside the synth, for tests
#
# It makes MIDI and sends it to the synth (SPMS1, the class of the gem, picoruby-spms1_type2/mrblib/spms1.rb) as one more MIDI input, which the
# synth merges with the others. sleep_ms gives the time back to the host (spms1_script_vm.h). Midi is
# as that of PRMC-1 (type-9), which takes a UART. After a change, run spms1/script_gen.sh.

class Midi
  def initialize(uart:)
    @uart = uart
  end

  def send_note_on(note_number, velocity, channel)
    @uart.write((0x90 + channel - 1).chr + note_number.chr + velocity.chr)
  end

  def send_note_off(note_number, velocity, channel)
    @uart.write((0x80 + channel - 1).chr + note_number.chr + velocity.chr)
  end
end

MIDI_CHANNEL = 1
NOTES        = [60, 64, 67, 72]  # C4, E4, G4, C5
STEP_MS      = 250               # the 8th note at 120 BPM
GATE_MS      = 125

midi = Midi.new(uart: SPMS1.new)
loop do
  NOTES.each do |note|
    midi.send_note_on(note, 100, MIDI_CHANNEL)
    sleep_ms(GATE_MS)
    midi.send_note_off(note, 64, MIDI_CHANNEL)
    sleep_ms(STEP_MS - GATE_MS)
  end
end
