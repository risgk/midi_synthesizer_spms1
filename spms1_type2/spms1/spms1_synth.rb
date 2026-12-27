# MIDI Synthesizer SPMS-1 (type-2): the synth for a Ruby program (a trial, on mruby/c and mruby)
#
# SPMS1.new starts the synth on core 1, with the pins of the I2S DAC (LRCLK is the one after bclk_pin;
# mute_off_pin: -1 for none). write and putc send it MIDI bytes, as those of UART in PicoRuby do, so
# that a program that writes MIDI to a UART can be given an SPMS1 instead. The methods with a _ before
# their names are those of spms1_synth.h, defined for each VM (spms1_synth_mrubyc.c, spms1_synth_mruby.c).

class SPMS1
  PORT = 2  # SPMS1_MIDI_PORT_SEQUENCER

  def initialize(data_pin: 9, bclk_pin: 10, mute_off_pin: 22)
    raise "SPMS-1 has not started" unless _start(data_pin, bclk_pin, mute_off_pin)
  end

  # Gives how many bytes the synth has taken: fewer than given if there is no room for more.
  def write(str)
    _midi_write(PORT, str)
  end

  def putc(ch)
    write(ch.is_a?(Integer) ? ch.chr : ch)
    ch
  end

  # How many bytes write takes now
  def writable
    _midi_writable(PORT)
  end
end
