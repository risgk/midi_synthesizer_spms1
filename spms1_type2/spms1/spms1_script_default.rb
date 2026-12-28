# Passes the MIDI on to the synth, in Ruby: what comes can be changed on its way
TRANSPOSE = 0

# These two start the audio and the MIDI: without them, there is no sound
synth   = SPMS1.new   # or, for PWM audio: SPMS1.new(audio: :pwm, pwm_l_pin: 20, pwm_r_pin: 21)
midi_in = MIDIIn.new  # USB and UART MIDI, message by message: only SPMS-1 has it. UART.new, as in PicoRuby, gives the bytes of UART

loop do
  while message = midi_in.read
    status, data_1, data_2 = message
    data_1 += TRANSPOSE if (status & 0xE0) == 0x80  # Note On and Note Off
    synth.message(status, data_1, data_2)
  end
  sleep_ms 1
end
