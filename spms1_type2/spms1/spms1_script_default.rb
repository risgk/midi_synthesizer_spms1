# Passes the MIDI on to the synth, in Ruby: what comes can be changed on its way
TRANSPOSE = 0

synth   = SPMS1.new
midi_in = MIDIIn.new

loop do
  while message = midi_in.read
    status, data_1, data_2 = message
    data_1 += TRANSPOSE if (status & 0xE0) == 0x80  # Note On and Note Off
    synth.message(status, data_1, data_2)
  end
  sleep_ms 1
end
