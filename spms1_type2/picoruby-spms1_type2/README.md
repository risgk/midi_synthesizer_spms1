picoruby-spms1_type2
====================

[日本語](README.ja.md)

SPMS-1 (type-2) as a gem of [PicoRuby](https://github.com/picoruby/picoruby), a trial: the synth runs on core 1 of
Raspberry Pi Pico 2, under R2P2 of PicoRuby or FemtoRuby, and a Ruby script on core 0 plays it by MIDI.

    require 'spms1_type2'
    synth = SPMS1.new
    synth.note_on(60)

- Run on the device (Pico 2) with FemtoRuby: I2S and PWM audio, and UART MIDI IN; and with PicoRuby: PWM audio and UART MIDI IN, the
  example compiled on the PC (app.mrb)
- FemtoRuby is recommended. PicoRuby has little memory left: compile the script on the PC, and even so, most likely
  no room for one like PRMC-1 (type-9) (see Notes)
- Also for mruby and mruby/c without R2P2, in a program of your own on the Pico SDK (see mruby and mruby/c)
- Not in PicoRuby or its gem lists: it is added to a checkout of PicoRuby 4.1.0, from this folder


## Building

What R2P2 itself needs (see its README), with GCC 15 (arm-none-eabi): an older one may make code too slow for the synth.
In a checkout of PicoRuby 4.1.0:

    ruby .../spms1_type2/picoruby-spms1_type2/install.rb .
    rake r2p2:femtoruby:pico2:prod

- `r2p2:picoruby:pico2:prod` for PicoRuby, and `pico2_w` for Pico 2 W (not built yet)
- The UF2 files that PicoRuby releases do not have the synth, and the one of FemtoRuby is for the first Pico (RP2040), on which
  the synth does not run: build it for Pico 2 as above
- "install.rb" adds a line to each "build_config/r2p2-*-pico2*.rb", and one to the end of R2P2's "CMakeLists.txt"; `--remove`
  takes them out. Nothing is copied: keep this folder where it is
- "example/app.rb", uploaded as "/home/app.rb" (R2P2 4.1.0 has no USB drive: with a console that speaks PicoModem, or
  PicoRuby's "mrbgems/picoruby-picomodem/tools/picomodem.rb"), runs at power-up: it sends the default patch as MIDI, passes
  UART MIDI IN (GP5) on to the synth, and plays a phrase until MIDI comes. Change its tables to change the sound


## Class SPMS1

- `SPMS1.new` starts the synth. There is one: another `new` gives the same, with the output of the first (in a script that the editor has sent to
  the device, that of the last, and without `audio`, the one that the UF2 file is for)
    - `SPMS1.new(audio: :i2s, data_pin: 9, bclk_pin: 10, mute_off_pin: 22)`: I2S, the default, with these pins by default
    - `SPMS1.new(audio: :pwm, pwm_l_pin: 28, pwm_r_pin: 27)`: PWM audio, without a DAC
- `note_on(note, velocity)`, `note_off(note)`, `control_change(number, value)`, `program_change(program)`, `pitch_bend(value)`,
  `nrpn(msb, lsb, value)`: on channel 1. They wait while there is no room
- `write(str)` takes MIDI bytes, and gives how many it took; `putc(ch)`; `writable`; `flush`, which does nothing, as for a UART
- `status`: a Hash with `:max_us`, the longest time to make a buffer since the last call, which must stay under `:budget_us`, and
  `:underruns`



## mruby and mruby/c

Without R2P2, "example/pico_sdk" is a whole program on the Pico SDK: "main.c" runs "script.rb" on core 0, on mruby 4.1.1 or mruby/c. In that folder:

    cmake -S . -B build -DPICO_SDK_PATH=... -DPICO_TOOLCHAIN_PATH=... -DMRBC=/path/to/mrbc -DSPMS1_VM=mruby
    cmake --build build -j

- `-DSPMS1_VM=mrubyc` for mruby/c. The UF2 file is "build/spms1_script.uf2"
- Run on the device (Pico 2) with I2S, on mruby and on mruby/c
- For a program of your own, what "main.c" and "CMakeLists.txt" do:
    - The synth: `include` "r2p2.cmake" at the end of its CMakeLists.txt
    - mruby: this folder is a gem for its build_config too (`conf.gem`), whose init mruby calls. Or build "src/spms1.c" with the program,
      and call `mrb_picoruby_spms1_type2_gem_init`
    - mruby/c, which has no gems: build "src/spms1.c" with `SPMS1_MRUBYC` defined, and call `mrbc_spms1_type2_init` after `mrbc_init_class`
    - The class, "mrblib/spms1.rb": in a gem of mruby, it is built in; otherwise, compile it with the script (`mrbc -B... spms1.rb script.rb`)
    - `sleep_ms`, a method the class waits by, which the program defines if its VM has none
    - There is no `require 'spms1_type2'`


## Notes

- Save does nothing, as the end of the flash is R2P2's file system: keep a patch in a script, as the example does
- While R2P2 writes a file, the synth plays on, and the MIDI waits
- The synth takes about 130 KB of the RAM and 270 KB of the flash
- What is left for Ruby, the VM's own included, is about 254 KB on FemtoRuby and 269 KB on PicoRuby. What scripts need, measured on
  a PC (32-bit; more on the device):

  | Script | FemtoRuby | PicoRuby |
  | :-- | --: | --: |
  | "example/app.rb" | 198 KB | 326 KB (too much) |
  | the same, compiled on the PC (app.mrb) | less | 224 KB (runs on the device) |
  | PRMC-1 (type-9), compiled on the PC | 116 KB | 283 KB (too much) |

- To compile a script on the PC: `build/r2p2-picoruby-pico2/bin/mrbc -o app.mrb app.rb` in the checkout (`r2p2-femtoruby-pico2` for
  FemtoRuby), and "/home/app.mrb" in place of "/home/app.rb"
- picoruby-psg uses core 1 too: not both at a time
