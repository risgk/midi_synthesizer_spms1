# Plays a phrase on SPMS-1, by the gem's class SPMS1: compiled with it ("mrblib/spms1.rb"), so that there is no require
synth = SPMS1.new  # I2S, on the pins of Pimoroni Pico Audio Pack; SPMS1.new(audio: :pwm) for PWM audio

synth.control_change(1, 32)  # the modulation wheel
while true
  [60, 63, 67, 70].each do |note|
    synth.note_on(note)
    sleep_ms 200
    synth.note_off(note)
    sleep_ms 50
  end
end
