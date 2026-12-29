# Passes the MIDI on to the synth, in Ruby: what comes can be changed on its way
TRANSPOSE = 0

# These two start the audio and the MIDI: without them, there is no sound
# The audio output, one of the three: that of the UF2 file (I2S or PWM audio), I2S, or PWM audio
synth = SPMS1.new
# synth = SPMS1.new(audio: :i2s, data_pin: 9, bclk_pin: 10, mute_off_pin: 22)  # LRCLK is GP11
# synth = SPMS1.new(audio: :pwm, pwm_l_pin: 28, pwm_r_pin: 27)
midi_in = SPMS1::MIDIIn.new  # USB and UART MIDI, message by message. UART.new(baudrate: 31_250), as in PicoRuby, gives the bytes of UART

loop do
  while message = midi_in.read
    status, data_1, data_2 = message
    data_1 += TRANSPOSE if (status & 0xE0) == 0x80  # Note On and Note Off
    synth.message(status, data_1, data_2)
  end
  sleep_ms 1
end
