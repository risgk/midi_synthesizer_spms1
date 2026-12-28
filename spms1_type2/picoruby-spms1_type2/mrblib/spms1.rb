# MIDI Synthesizer SPMS-1 (type-2) for PicoRuby and FemtoRuby, mruby and mruby/c: the synth on core 1, played by MIDI.
# The scripts and the phrase in Ruby of the sketch have it too (after a change, run spms1/script_gen.sh)
#
#   require 'spms1_type2'
#   synth = SPMS1.new
#   synth.note_on(60)
#
# `write` takes a String of MIDI bytes and `putc` a byte, as those of UART do, so that a program that writes MIDI to a
# UART can be given an SPMS1 instead. `writable` is how many bytes `write` takes now.
class SPMS1
  # audio: :i2s, with the pins of the DAC (LRCLK is the one after bclk_pin; mute_off_pin: -1 for none), or :pwm, with
  # those of PWM audio; nil: I2S, or in a script sent to the device, the output that its UF2 file is for, on its own pins.
  # The first SPMS1.new of a power-up decides; in a script sent to the device, the last one, so make it before the pins are used.
  def initialize(audio: nil, data_pin: 9, bclk_pin: 10, mute_off_pin: 22, pwm_l_pin: 28, pwm_r_pin: 27)
    raise ArgumentError, "audio: :i2s or :pwm" unless audio.nil? || audio == :i2s || audio == :pwm
    pwm_audio = audio.nil? ? -1 : (audio == :pwm ? 1 : 0)
    raise "SPMS-1 has not started (are the pins of the audio free?)" unless _start(data_pin, bclk_pin, mute_off_pin, pwm_l_pin, pwm_r_pin, pwm_audio)
  end

  def putc(ch)
    write(ch.is_a?(Integer) ? ch.chr : ch)
    ch
  end

  # As that of UART: nothing to do, as the synth takes the bytes by itself
  def flush
    self
  end

  # A MIDI message, whole: waits while there is no room for it
  def message(status, data_1 = -1, data_2 = -1)
    sleep_ms 1 until _send(status, data_1, data_2)
  end

  def note_on(note, velocity = 100)
    message(0x90, note, velocity)
  end

  def note_off(note, velocity = 64)
    message(0x80, note, velocity)
  end

  def control_change(number, value)
    message(0xB0, number, value)
  end

  def program_change(program)
    message(0xC0, program)
  end

  # 0 to 16383, 8192 at the center
  def pitch_bend(value)
    message(0xE0, value & 0x7F, value >> 7)
  end

  # An entry of the patch (see "NRPN" in spms1_patching.md)
  def nrpn(msb, lsb, value)
    message(0xB0, 99, msb)
    message(0xB0, 98, lsb)
    message(0xB0, 6, value)
  end

  # The time to make a buffer since the last call, which must stay under :budget_us, and more
  def status
    {
      min_us: _status(0), max_us: _status(1), budget_us: _status(2), underruns: _status(3),
      clock_khz: _status(4), stopped: _status(5) == 1
    }
  end
end
