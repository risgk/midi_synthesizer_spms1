# MIDI Synthesizer SPMS-1 (type-2): SPMS1 (mrblib/spms1.rb) as a sink of MIDIBASE::Router, of
# picoruby-midibase, as PSG::Synth of picoruby-psg is (a trial, run on CRuby only so far; not in the
# sequencer's bytecode):
#
#   router.connect(:uart, SPMS1.new, only: MIDIBASE::CHANNEL_EVENTS)

class SPMS1
  def handle(event, source: nil, priority: 0, timestamp_us: nil, **_context)
    handle_midi(event, source, priority, timestamp_us)
  end

  # Sends the event whole or not at all. The synth has one voice, the last note's, whatever the priority.
  def handle_midi(event, _source, _priority, _timestamp_us)
    str = ""
    MIDIBASE.encode(*event).each { |byte| str << byte.chr }
    return false if writable < str.bytesize

    write(str)
    true
  end
end
