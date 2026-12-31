MIDI Synthesizer SPMS-1 (type-2): Scripting
===========================================

- [README](./README.md) / [日本語版](./spms1_scripting.ja.md)

A script in Ruby plays the synth, and takes the MIDI on its way to it: to change what is played, to add to it, or to play by itself. It can also use knobs, buttons and LEDs on the
pins of the board. The same script runs in the browser and on the device. How it is built is in [Development](./spms1_development.md#scripts-in-ruby).


## Getting Started

1. Open the Script tab of the editor, and choose an example, or write a script
2. Select "SPMS-1 Web (Built-in)" in "MIDI Out", and press "Run": the script runs in the browser. Knobs, buttons, LEDs, and Unit 8Angle and Unit ByteSwitch of I2C are on the screen,
   for those of the script
3. Select the device in "MIDI In" and "MIDI Out", and press "Send to Device": the script is kept in the flash of the device, and runs at once and from each power-on

- The device keeps one script, of up to about 32 KB when compiled. "Clear Device" erases it, and the synth plays by MIDI as before
- "Check Device" shows whether the script runs, and the last line that it printed (`puts`, `print`, `p` and `printf`)
- The patch is apart from the script: the editor edits it while the script runs

The shortest one passes the MIDI on as it is:

```ruby
synth = SPMS1.new
midi_in = SPMS1::MIDIIn.new

loop do
  while message = midi_in.read
    status, data_1, data_2 = message
    synth.message(status, data_1, data_2)
  end
  sleep_ms 1
end
```

`SPMS1.new` starts the audio, and `SPMS1::MIDIIn.new` (or `UART.new`) the MIDI. **Without these two, there is no sound**, also once the script has stopped.


## Playing the Synth

`SPMS1.new` starts the synth, with an audio output:

| | |
| :-- | :-- |
| `SPMS1.new` | The output that the UF2 file is for |
| `SPMS1.new(audio: :i2s, data_pin: 9, bclk_pin: 10, mute_off_pin: 22)` | I2S. LRCLK is the pin after `bclk_pin` |
| `SPMS1.new(audio: :pwm, pwm_l_pin: 28, pwm_r_pin: 27)` | PWM Audio |

- Either UF2 file has both outputs. The pins are those above when they are left out
- Call it first, before `GPIO.new` and the others: a pin that is already in use is refused, with an exception

The methods, on MIDI channel 1, the one that the synth plays on:

- `note_on(note, velocity)`, `note_off(note)`, `control_change(number, value)`, `program_change(program)`, `pitch_bend(value)` (0 to 16383, 8192 at the center)
- `nrpn(msb, lsb, value)`: changes the patch (see [Patching](./spms1_patching.md))
- `message(status, data_1, data_2)`: a message as `SPMS1::MIDIIn#read` gives it. Data of -1, or left out, is not sent: `message(0xC0, 8, -1)` and `message(0xC0, 8)` send 2 bytes, `C0 08`,
  and `message(0xF8)` sends 1

While the synth has no room for a message, they wait: none is lost. The synth is monophonic, and does not use the velocity (see "Examples" for a way to).


## Taking the MIDI

`SPMS1::MIDIIn` gives the MIDI of USB and UART, a message at a time as `[status, data_1, data_2]`, or `nil` when there is none. From its `new` on, the script passes the MIDI on to the synth; once
the script has ended, it goes to the synth by itself.

| The message | `status & 0xF0` | `data_1` | `data_2` |
| :-- | :-- | :-- | :-- |
| Note Off | `0x80` | The note | The velocity |
| Note On | `0x90` | The note | **The velocity** (0 is a Note Off) |
| Polyphonic Aftertouch | `0xA0` | The note | The pressure |
| Control Change | `0xB0` | The number | The value |
| Program Change | `0xC0` | The program | -1 |
| Aftertouch | `0xD0` | The pressure | -1 |
| Pitch Bend | `0xE0` | The lower 7 bits | The upper 7 bits |

- A message is of 3 bytes at most: Program Change and Aftertouch are of 2, and Clock and the like of 1. The Array always has 3 elements, with -1 for the data that there is not
- Every message comes with its status, also when the keyboard leaves it out (running status), and a Clock in the middle of a message does no harm
- `status & 0x0F` is the channel, 0 for channel 1. The messages of all the channels come
- Clock, Start, Continue and Stop come too, as a `status` of `0xF8`, `0xFA`, `0xFB` and `0xFC`
- **SysEx, NRPN and RPN (CC#6 and CC#98-101), and the Channel Mode messages (CC#120-127, as All Notes Off) do not come**: they go to the synth by themselves. The editor edits the patch by SysEx
  and NRPN, so it works whatever the script does

**Call `read` often, until it gives `nil`**, with short sleeps between (`sleep_ms 1` to `10`):

- When a script leaves 128 messages unread, the MIDI inputs wait, the editor with them, until it reads again
- UART MIDI cannot wait: what does not fit is lost, after about 0.2 seconds of MIDI at its full rate, and a note may stay on


## UART MIDI

`UART.new(baudrate: 31_250)` takes and sends the raw bytes of UART MIDI, as in PicoRuby:

- `write(string)` sends bytes to MIDI OUT. `read` gives those that have come, or `nil`; `read(size)` so many, or `nil` while there are fewer
- `baudrate` is from 1200 to 115200, and **9600 when it is left out**, as in PicoRuby: MIDI needs `31_250`
- Every byte comes as it is, SysEx and NRPN too, and none goes to the synth by itself. The script finds the messages by itself:
  a keyboard may leave out the status when it is the same as the one before (running status), and a Clock may come in the middle of a message

Either of the two starts UART MIDI, and one is enough for most scripts:

| | USB MIDI in | UART MIDI in | UART MIDI out |
| :-- | :-- | :-- | :-- |
| `SPMS1::MIDIIn` | To `SPMS1::MIDIIn` | To `SPMS1::MIDIIn` | None |
| `UART` | To the synth by itself | To `UART` | From `UART` |
| Both | To `SPMS1::MIDIIn` | To `UART` | From `UART` |

- `SPMS1::MIDIIn` is for a script that changes what is played, or adds to it. `UART` is for a synth on MIDI OUT, and for a script that is to run on PicoRuby too
- The pins are GP4 (TX) and GP5 (RX), or those told: `SPMS1::MIDIIn.new(txd_pin: 12, rxd_pin: 13)`, and the same for `UART.new`
- With `SPMS1::MIDIIn.new` alone, the baud rate is 31250. The pins and the baud rate are the same for both: after `UART.new`, `SPMS1::MIDIIn.new` keeps those told there
- A script with neither has GP4 and GP5 free. Another script can then only be sent by USB


## Knobs, Buttons and LEDs

The names are those of PicoRuby, and have a part of its methods. A pin that is in use is refused, with an `ArgumentError`.

- `GPIO.new(18, GPIO::IN | GPIO::PULL_UP)`: `read`, `write(value)`, `high?` and `low?`. GP25 is the LED on the board
- `ADC.new(26)`, GP26 to GP28: `read_raw` (0 to 4095), and `read` or `read_voltage` (0.0 to 3.3)
- `PWM.new(25, frequency: 1000, duty: 50)`: `frequency(value)`, `period_us(value)` and `duty(value)`, in %
- `I2C.new(unit: :RP2040_I2C1, frequency: 100_000, sda_pin: 6, scl_pin: 7)`: `write(address, bytes...)` and `read(address, size)`
    - With bytes to write first, `read(address, 1, register)` has no STOP between the two (a repeated START), as in PicoRuby. For a part that needs the STOP, as Unit 8Angle may,
      call `write` and then `read`
- `Machine.board_millis`, and `Time.now`, the time since the start: to wait for a time while the loop goes on reading the MIDI


## Examples

The Script tab has these, whole. Start from the one nearest to what you want:

| Example | What it does | See it for |
| :-- | :-- | :-- |
| MIDI Through (the default) | Passes the MIDI on, transposed by `TRANSPOSE` | The basic form |
| Phrase | Plays a phrase, and the keyboard still plays | Playing by itself |
| Arpeggiator | Plays the notes of the chord pressed one by one | The notes that are held |
| Knob, Button and LED | The knob turns the cutoff, and the button plays a note | `ADC` and `GPIO` |
| Glowing LED | Sweeps the filter, and the LED glows with it | `PWM`, and reading the MIDI while it waits |
| 8Angle and ByteSwitch | A sequencer of 8 steps, with the two units | `I2C` |
| PRMC-1 (type-9) + SPMS-1 | [PRMC-1 (type-9)](https://github.com/risgk/midi_controller_prmc1/tree/main/prmc1_type9) with SPMS-1 as its own sound | A large script |

Those here are parts, for the loop of the shortest one above, in place of `synth.message(status, data_1, data_2)`.

The velocity on the Breath signal (CC#2), which the patch can send to a filter, for one: a harder note is brighter

```ruby
synth.control_change(2, data_2) if (status & 0xF0) == 0x90 && data_2 > 0
synth.message(status, data_1, data_2)
```

The notes on MIDI channel 2 play the synth, and the other channels do not. Leave the MIDI Channel of the editor at 1. What `read` does not give, All Notes Off for one, stays on its
own channel

```ruby
if status < 0xF0
  next if (status & 0x0F) != 1  # channel 2; drops the others
  status &= 0xF0                # to channel 1
end
synth.message(status, data_1, data_2)
```

The notes to a synth on MIDI OUT too, with `uart = UART.new(baudrate: 31_250)` before the loop. The MIDI that comes is then that of USB alone

```ruby
uart.write(status.chr + data_1.chr + data_2.chr) if (status & 0xE0) == 0x80
synth.message(status, data_1, data_2)
```


## Troubleshooting

- **No sound**: call both `SPMS1.new` and `SPMS1::MIDIIn.new` (or `UART.new`), and pass the messages on with `synth.message`. "Check Device" shows an exception, if one stopped the script
- **The device does not answer the editor**: the script may not read its MIDI. Power the device off and on, and send another script, or "Clear Device", before you play
- **After a crash**, or 10 seconds in one call that cannot stop, the device starts again without the script, and without the audio and UART MIDI. Send another script by USB MIDI, or "Clear Device".
  Otherwise, the script runs again from the next power-on
- **Out of memory**: a script has 32 KB on the device. A build with mruby in place of mruby/c has 128 KB, and more of Ruby (see [Development](./spms1_development.md#scripts-in-ruby))
