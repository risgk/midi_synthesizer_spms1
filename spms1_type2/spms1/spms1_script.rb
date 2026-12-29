# MIDI Synthesizer SPMS-1 (type-2): the hardware of the board for a script of the user, compiled with it after
# class SPMS1 (picoruby-spms1_type2/mrblib/spms1.rb). The names are those of PicoRuby, for what is used the most; the methods
# with "_" are in spms1_script.c.

class LoadError < StandardError
end

# The classes are here already
def require(name)
  return true if ["spms1_type2", "gpio", "adc", "pwm", "i2c", "uart", "time", "machine"].include?(name)
  raise LoadError, "cannot load such file -- #{name}"
end

def sleep(seconds)
  sleep_ms((seconds * 1000).to_i)
end

# The MIDI from the keyboard or the controller, on all the inputs. Without this, it goes to the synth by itself; from
# SPMS1::MIDIIn.new on, it is the script that passes it on, until the script ends. The patch from the editor (SysEx, NRPN) does
# not come here: it still goes to the synth by itself.
# UART MIDI starts with this, or with UART.new: a script with neither has USB MIDI only, and the pins free. GP4 and GP5 without the pins
class SPMS1
  class MIDIIn
    def initialize(txd_pin: -1, rxd_pin: -1)
      raise ArgumentError, "SPMS1::MIDIIn: the pins of UART MIDI cannot be used" if _midi_open(txd_pin, rxd_pin) < 0
    end

    # A message as [status, data 1, data 2], which SPMS1#message takes (-1 for the data that it does not have), or nil. Clock,
    # Start, Continue and Stop (0xF8, 0xFA to 0xFC) come too
    def read
      message = _midi_read
      return nil if message < 0
      data_1 = (message >> 8) & 0xFF
      data_2 = message >> 16
      [message & 0xFF, data_1 == 0xFF ? -1 : data_1, data_2 == 0xFF ? -1 : data_2]
    end
  end
end

# UART MIDI, as it is: from UART.new on, its input goes to this alone, not to the synth nor to SPMS1::MIDIIn. USB MIDI is not in it.
# The baud rate is 1200 to 115200, and 9600 when it is left out, as in PicoRuby: MIDI needs 31250
class UART
  def initialize(unit: nil, txd_pin: -1, rxd_pin: -1, baudrate: 9600)
    raise ArgumentError, "UART: the pins or the baud rate cannot be used" if _uart_open(txd_pin, rxd_pin, baudrate) < 0
  end

  def write(data)
    size = data.size
    sent = _uart_write(data)
    while sent < size  # waits for room
      sleep_ms 1
      sent += _uart_write(data[sent, size - sent])
    end
    size
  end

  # So many bytes, or nil while there are fewer; without a size, all that there are, or nil
  def read(size = nil)
    available = _uart_available
    size ||= available
    return nil if available == 0 || available < size
    _uart_read(size)
  end

  def bytes_available
    _uart_available
  end

  def flush
    self
  end
end

# The time since the start, as there is no clock
class Time
  attr_reader :usec, :to_i

  def self.now
    Time.new
  end

  def initialize
    @usec = _clock(1)
    @to_i = _clock(2)
  end
end

class Machine
  def self.board_millis
    _clock(0)
  end
end

class GPIO
  IN         = 0x01
  OUT        = 0x02
  HIGH_Z     = 0x04
  PULL_UP    = 0x08
  PULL_DOWN  = 0x10
  OPEN_DRAIN = 0x20

  attr_reader :pin

  def initialize(pin, flags)
    raise ArgumentError, "GPIO: IN or OUT" if (flags & (IN | OUT | HIGH_Z)) == 0
    raise ArgumentError, "GPIO: GP#{pin} cannot be used" if _gpio_init(pin, flags) < 0
    @pin = pin
  end

  def read
    _gpio_read(@pin)
  end

  def write(value)
    _gpio_write(@pin, value)
  end

  def high?
    read == 1
  end

  def low?
    read == 0
  end
end

class ADC
  attr_reader :input

  def initialize(pin)
    raise ArgumentError, "ADC: GP#{pin} cannot be used (GP26 to GP28 can)" if _adc_init(pin) < 0
    @pin = pin
    @input = pin - 26
  end

  # 0 to 4095
  def read_raw
    _adc_read(@pin)
  end

  # In volts, 0.0 to 3.3
  def read_voltage
    _adc_read(@pin) * 3.3 / 4095
  end

  def read
    read_voltage
  end
end

class PWM
  # frequency in Hz, duty in %
  def initialize(pin, frequency: 0, duty: 50)
    @pin = pin
    @frequency = frequency
    @duty = duty
    raise ArgumentError, "PWM: GP#{pin} cannot be used" if _update < 0
  end

  def frequency(value)
    @frequency = value
    _update
    value
  end

  def period_us(value)
    frequency(1000000 / value)
  end

  def duty(value)
    @duty = value
    _update
    value
  end

  def _update
    _pwm_set(@pin, @frequency.to_i, (@duty * 100).to_i)
  end
end

class I2C
  def initialize(unit: nil, frequency: 100000, sda_pin: -1, scl_pin: -1, timeout: 500)
    # :RP2040_I2C1 is 1; with no unit, it is by the pins (GP2 and 3, 6 and 7, ... are of I2C1)
    @unit = unit ? (unit.to_s[-1] == "1" ? 1 : 0) : (sda_pin >= 0 ? (sda_pin >> 1) & 1 : 0)
    @timeout = timeout
    # With no pins, I2C1 is on GP6 and GP7 (Grove Shield for Pi Pico); I2C0 has none of its own, as those are used
    raise ArgumentError, "I2C: the pins cannot be used" if _i2c_init(@unit, frequency, sda_pin, scl_pin) < 0
  end

  # Integers, Strings and Arrays of Integers
  def write(address, *outputs, timeout: @timeout)
    _write(address, outputs, timeout, 0)
  end

  # With outputs, it writes them first, and reads on without a STOP between (a repeated START). For a part that needs the STOP,
  # call write, and then read without outputs
  def read(address, size, *outputs, timeout: @timeout)
    _write(address, outputs, timeout, 1) if outputs.size > 0
    data = _i2c_read(@unit, address, size, timeout)
    raise IOError, "I2C read failed" unless data
    data
  end

  def _write(address, outputs, timeout, nostop)
    data = ""
    outputs.each do |output|
      if output.is_a?(Array)
        output.each { |byte| data << (byte & 0xFF).chr }
      else
        data << (output.is_a?(Integer) ? (output & 0xFF).chr : output)
      end
    end
    raise IOError, "I2C write failed" if _i2c_write(@unit, address, data, timeout, nostop) < 0
    data.size
  end
end
