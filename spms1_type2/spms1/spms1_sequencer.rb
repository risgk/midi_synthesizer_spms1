# MIDI Synthesizer SPMS-1 (type-2): a sequencer, in Ruby, run by mruby/c beside the synth (a trial)
#
# It makes MIDI and sends it to the synth as one more MIDI input, which the synth merges with the others.
# SynthMidiOut#write takes a String of MIDI bytes, as UART#write of PicoRuby does, and sleep_ms gives
# the time back to the host (spms1_sequencer.c defines both). The names of Midi's methods are those of
# PRMC-1 (type-9). After a change, run spms1/sequencer_gen.sh.

class Midi
  def initialize(out)
    @out = out
  end

  def send_note_on(note_number, velocity, channel)
    @out.write((0x90 + channel - 1).chr + note_number.chr + velocity.chr)
  end

  def send_note_off(note_number, velocity, channel)
    @out.write((0x80 + channel - 1).chr + note_number.chr + velocity.chr)
  end
end

MIDI_CHANNEL = 1
NOTES        = [60, 64, 67, 72]  # C4, E4, G4, C5
STEP_MS      = 250               # the 8th note at 120 BPM
GATE_MS      = 125

midi = Midi.new(SynthMidiOut.new)
loop do
  NOTES.each do |note|
    midi.send_note_on(note, 100, MIDI_CHANNEL)
    sleep_ms(GATE_MS)
    midi.send_note_off(note, 64, MIDI_CHANNEL)
    sleep_ms(STEP_MS - GATE_MS)
  end
end
