MIDI Synthesizer SPMS-1 (type-2): Development
=============================================

- [README](./README.md) / [日本語版](./spms1_development.ja.md)


## Debug Print

- USB CDC (the serial port next to USB MIDI on the same cable)
- UART can be used instead: comment out `SPMS1_DEBUG_PRINT_USE_USB_SERIAL`
    - Speed: 115200 bps
    - GP0 and GP1 pins are used by UART0 TX and UART0 RX
- On by default (`SPMS1_USE_DEBUG_PRINT`); it costs the synth little, as core 0 prints
- A report every 256 loops of core 0, about 0.3 s:
    - `min` and `max`: the time of a buffer of 64 samples in us, since the last report, against
      the 1333 us it lasts; `min` is the synth alone, and the gap up to `max` is what core 0 and the
      interrupts take from it
    - `gc roots` and `peak`: the GC roots in use, sampled, for sizing `sp_gc_roots`; then `midi queue`, the most
      bytes of MIDI that waited for core 1 on a port since the last report
    - `underruns`: how many times the output's DMA has passed the synth since the start, a click
      each while anything sounds; it should stay at 0. The writes to the output come after the span
      `min` and `max` measure, about 40 us a buffer with PWM Audio and less with I2S, so a count
      here is the first sign that a buffer runs over; then `clock`, the system clock in kHz
    - `patch`, after a blank line: the name of the patch the synth has (channel 1), and `#0`-`#7` on the lines below:
      those of the programs kept ("---" for none), one a report in turn, all of them in about 2 s;
      every report prints the same bytes, so that it costs core 0 the same whatever changed


## Runtime

- Core 1 runs the synth (`Spms1.process_buffer`, in RAM), a buffer of 64 samples (1.33 ms at 48 kHz) at a
  time, with 2 buffers queued for the output. 64 is kept: fewer would cost more per sample, and
  leave less room for what core 0 takes
- A buffer should take less than 1333 us on average, and more only now and then: the output's
  queue takes up the delay of a slow buffer, but not for long. What writes the output must stay
  in RAM with the synth: when the samples were rounded with `lroundf`, a library call that runs
  from the flash, the output's DMA passed the synth a few times a second with PWM Audio at 1255 us
  a buffer, though `max` never showed it, as core 0's use of the flash held the calls up now and
  then; truncating them in an instruction instead brought `underruns` to 0. As a buffer takes about the same time whatever comes (see Writing a Module), the maximum
  is what to watch, and `underruns` says whether it ever ran over
- A buffer takes nothing from the flash, code or data, so that the synth does not wait for what core 0 does
  with it: `Spms1.process_buffer` and what it calls are in `.time_critical`, which is in RAM, and
    - `memset`, which GCC calls by itself to clear the GC root frames, is `spms1_ram_memset` ("spms1_synth.cpp"),
      by the name "spinel_rt_mcu_head.h" gives it
    - "spinel_rt_mcu_cold.h" defines `SP_GC_SLOT_PTR` of the runtime again, set a member at a time, as GCC keeps a
      template of the compound literal in the flash
    - `loop1` enters `Spms1_main_try`, which calls `setjmp` in the flash, once for all of the buffers
      (`spms1_process_buffers` in "spms1_run.h")

  `sh sim_load/estimate.sh` lists what is taken from the flash, or prints `from the flash: nothing`; it does not run the
  code that writes the output. The exception is what a message asks for (Load, Save, Reset and the like)
- Core 0 passes the bytes of USB MIDI and UART MIDI on to a queue for each, as many as there are and
  fit, then sleeps for 1 ms (`delay(1)`). Core 1 parses and handles them, in Ruby, at the start of the
  next buffer (see MIDI in Ruby)
- Mute (NRPN 117/0) fades the output out and in over 4 ms, and holds it silent for 9 buffers at
  least, which flushes the chorus and the limiter's look-ahead; the modules keep running
- Save (NRPN 117/2) is written once the output is silent, by core 0: core 1
  leaves the image in RAM and asks for it, and `spms1_task`, which the sketch calls in its loop, erases and
  writes the program's sector of the flash, only if it differs. That stops core 0 for about 50-100 ms, but not
  the synth, which plays on from RAM. The flash cannot be read meanwhile, so until it is written core 1 takes no MIDI
  and puts no program on (`get_midi_storing`), and what it calls to ask is in RAM. The 8 programs take a 4 KB sector each, the 32 KB below the file system
  (none) and the EEPROM's sector at the end of the flash, unused but for the patch Save kept there
  before v0.8.0, read as program #0 until #0 is saved; the sketch keeps nothing if it reaches them.
  The image and its checks are described in "spms1_midi_state.h"
    - Keep the flash as it is built (Flash Size 4MB, no file system: `flash=4194304_0`, the default
      of the board): the programs are found below the file system, so a build that gives it room
      looks for them elsewhere and finds none, though the ones saved stay where they were until
      written over
- A Program Change #0-15 fades the output out, and core 1 puts the program back
  once it is silent (`load_program_patch`, after the buffer is written), holds it silent for 11 ms
  and fades it in, as for Mute. Putting it back takes about 71 us at v0.8.0 (`sh sim_load/estimate.sh
  --program-load`), at most once a buffer, while silent: the buffer after it may start that much
  later, which the ring absorbs


## PC Simulators

The C hosts ("sim_spinel", "sim_render", and SPMS-1 Web in "web") keep the MIDI with the sketch's own
"spms1_midi_state.h", the tables "spms1_main.rb" reads, so a change there reaches the device and all of
them at once, and run the same parser and handlers in Ruby, compiled by Spinel with the synth
(see MIDI in Ruby). They take the signal bus and the run order from the
sketch's "spms1_bus.h" as well, and the reads of the CC values and the NRPN table from "spms1_midi_read.h",
which "spms1_midi_state.h" includes. "sim_cruby" keeps a Ruby copy of both in "sim_cruby/spms1_c_midi.rb".

The simulators are developed and tested on Windows. macOS and Linux are supported on a best-effort
basis, written to their APIs but without the machines to try them on. The GitHub Actions workflow
("SPMS-1 (type-2) Build (UF2 and Web)") builds sim_spinel and sim_render on Windows, macOS and Linux and runs
the offline renders there, and compares them with CRuby on Linux; neither is tried with audio or MIDI hardware
(on Linux, sim_spinel was run once with a FIFO standing in for the MIDI device and ALSA's file
plugin for the audio).

- Spinel output (experimental): "sim_spinel" -- builds "spms1_main.c" and the runtime in "spms1", unmodified,
  for Windows, macOS or Linux and runs it in real time, with audio out through PortAudio and MIDI in
  through WinMM, CoreMIDI, or the ALSA raw MIDI devices ("/dev/snd/midiC*D*"). Build with
  `sh sim_spinel/build.sh` (MinGW gcc in Git Bash on Windows, clang on macOS, cc on Linux), then run
  `build/sim_spinel/spms1_sim --midi-in NAME`; `--list` shows the MIDI inputs
    - The build first regenerates "spms1_main.c" with Spinel, found on the PATH or, on Windows,
      inside WSL, passing it the type seeds in "spms1/sig". `--no-spinel`, or no Spinel to be found,
      builds the one already here
    - PortAudio is loaded at run time. The PortAudio project releases source only; on Windows,
      install it into RubyInstaller's MSYS2 with
      `ridk exec pacman -S mingw-w64-ucrt-x86_64-portaudio` (the simulators look there), and on
      macOS with `brew install portaudio`, and on Linux with the package of the distribution
      (`sudo apt install libportaudio2` on Debian and Ubuntu). `SPMS1_PORTAUDIO_DLL` gives a path of your own
    - Linux: `--host alsa` or `--host jack` picks the PortAudio host API (PortAudio's default otherwise).
      A MIDI keyboard or interface on USB shows up as a raw MIDI device; a software port of the ALSA
      sequencer (a virtual keyboard) has none, so it cannot be used
- CRuby (experimental): "sim_cruby" -- runs "spms1_main.rb" itself on CRuby, with PortAudio
  through the ffi gem, installed as above, and MIDI in through WinMM on Windows and the unimidi
  gem on macOS: `ruby sim_cruby/spms1_sim.rb --midi-in NAME`. The interpreter does not keep up
  with the default patch in real time
    - Offline, with no gems: `ruby sim_cruby/spms1_render.rb` takes the same options as "sim_render" below
      and writes "spms1_render_cruby.wav". `ruby sim_cruby/spms1_compare.rb A.wav B.wav` compares two renders
- Offline render of the Spinel output: "sim_render" -- builds "spms1_main.c" and the runtime, unmodified,
  as "sim_spinel" does, and runs the whole synth faster than real time into a WAV file (48 kHz, 24 bit,
  stereo). The signals bus, the run order and the NRPN table are all there, so a routing is heard as
  the device plays it. Needs only a C compiler, on Linux, macOS, or Windows (MinGW gcc in Git Bash):
  `sh sim_render/build.sh`, then `build/sim_render/spms1_render`
    - `--patch FILE`: a patch copied from the editor with Format "MIDI bytes (hex)" (';' starts a comment),
      taken after the synth has written its default patch, as a patch sent after power-up is
    - `--score FILE`: the MIDI to play, a line each, the time in seconds and then the bytes in hex,
      e.g. `1.5 80 3C 40`. Without it, note 60 is held from 0 s to 1 s
    - `--seconds N` (default 4) and `--out FILE` (default "spms1_render.wav")
    - It prints the peaks and a hash of the samples, so two renders can be told apart at a glance:
      the editor's "Bass Lead" patch renders to the same hash as no patch at all. GCC and clang render the
      same, the Float literals being float in the C itself (`SP_FLT`)
    - It also checks the GC, and exits with 1 (failing "compare_with_cruby.sh" and the GitHub Actions
      workflow) unless both hold: that nothing is allocated while the synth plays,
      as a collection would interrupt the audio on the device, and that no GC root goes past
      `sp_gc_roots`, which the newlib port sizes for the MCU (`SP_GC_STACK_MAX`), onto the heap. A Spinel
      release that boxes a value the previous one kept unboxed fails the first; the second is checked
      only here, with `SP_GC_ROOT_OVERFLOW_CHECK`, so as to cost the device nothing
    - The build regenerates "spms1_main.c" with Spinel first, as "sim_spinel" does (`--no-spinel` to skip)
    - `sh sim_render/compare_with_cruby.sh [--patch FILE] [--score FILE] [--seconds N]` renders the same
      patch and score with this and with CRuby running "spms1_main.rb" itself, and compares them, so it
      tells whether the C that Spinel made does what the Ruby says. The comparison is of short-time
      spectra, relative to the signal: float (Spinel's output) and double (CRuby) let the oscillators'
      phase drift apart, which differs sample by sample but not in the spectra. Precision stays below
      about -35 dB, and a different routing, or a CC value 4 steps away, lands above -10 dB; the limit
      is -25 dB (`ruby sim_cruby/spms1_compare.rb --limit DB` for another). The chorus is the
      exception: it turns the drift of its LFO's phase into one of the delay it swings, and a high note
      played some seconds into a render can pass -25 dB from precision alone (C7 at 6 s, about -21 dB).
      Keep a render that has to pass to about 4 s, or take the chorus out of it with its Mix or Depth


## MIDI in Ruby

The MIDI is parsed and handled in Ruby, compiled by Spinel with the synth, so that it runs on core 1 of the
device, and the same in sim_spinel, sim_render and SPMS-1 Web. The host only passes the bytes on.

- "spms1/spms1_midi_parser.rb": from the bytes to messages. `midi_receive`, which the synth calls at the start
  of each buffer, takes at most 16 bytes, of all the ports in turn (12,000 bytes a second, about four times
  what a MIDI cable brings); the values of a SysEx are written 16 a buffer; and after work on a whole patch
  (Reset, Save, Load, Clear) no byte is taken for 8 buffers. The rest waits in the queue, in order, so that a burst of
  MIDI cannot take a buffer over its time
- "spms1/spms1_control.rb": the handlers, which fill the tables of "spms1_midi_state.h" that the synth reads:
  notes (with the one-note legato), CCs (the NRPNs and the Channel Mode among them), the system entries,
  Program Change, Pitch Bend, and the SysEx of NRPN values and of the name
- The tables, and the work on whole patches (Reset, Save, Load, the flash), stay in C, which the handlers
  call through the module `Host`, declared in "spms1/spms1_control_host.rb" (`ffi_func`): its methods are the
  C functions of the same names in "spms1_midi_state.h"
- The ports (USB, UART, and the script) are merged by the message: each has a queue and a parser of its own, so
  a message on one may come while another's is not complete
- "sim_cruby" runs the same .rb files on CRuby, with the tables and `Host` in Ruby ("sim_cruby/spms1_c_midi.rb"). After a
  change to the .rb files, regenerate "spms1/spms1_main.c" as after any change to the synth's


## API

"spms1/spms1_synth.h" is the synth as a part of another program: `spms1_start` starts it on core 1,
`spms1_midi_write` sends it MIDI bytes, and `spms1_task`, called often from core 0's loop, writes a Save to the flash.
That is all a program needs, as everything the synth does is asked for in MIDI. `spms1_midi_read` gives what it sends back (a Dump), and `spms1_get_status` what Debug Print shows.

- "spms1/spms1_synth.cpp" has it for the device, on Arduino-Pico, and "spms1/spms1.ino" is a program on it: USB
  MIDI, UART MIDI and Debug Print. "spms1/spms1_synth_host.h" has it for the simulators and SPMS-1 Web
- For a program in Ruby, the class `SPMS1` of the gem, "picoruby-spms1_type2/mrblib/spms1.rb", has `write` as that of PicoRuby's UART,
  and "spms1/spms1_synth_ruby.c" is what it calls, for mruby and mruby/c, in the gem and the sketch alike.
  "picoruby-spms1_type2/example/midibase.rb" makes it a sink of picoruby-midibase
- "picoruby-spms1_type2" is the synth as a gem of PicoRuby and FemtoRuby (R2P2), and for mruby and mruby/c on the Pico SDK (see "picoruby-spms1_type2/README.md")
- A program that writes the flash itself does it between `spms1_flash_begin` and `spms1_flash_end`: the synth then keeps
  to what is in RAM, and the MIDI waits
- Without Arduino, on the Pico SDK alone, "pico_sdk/CMakeLists.txt" builds "spms1_synth.cpp" with "pico_sdk/main.c", a
  program that does what the sketch does (see "Required Software for Modification" in README.md for the commands)
    - In an emulator, the sound and what is written to the registers of the audio output are the same as the sketch's
    - Use GCC 15, the one Raspberry Pi's tools give with the Pico SDK 2.3: the load is about the same as the sketch's. GCC 13,
      as of some Linux distributions, makes code that takes almost all of the budget
- Save writes the flash below its last 4 KB sector. In a program that has something else there, such as a file
  system, build with `SPMS1_NO_SAVE` ("spms1_synth.h", or `-DSPMS1_NO_SAVE=ON` with the Pico SDK): no Save, and the flash is not touched


## Phrase in C or Ruby

A phrase, a program on the API for tests: it sends MIDI as one more port, merged with
the others. The same phrase in three ways, one of which is built; the output is the same to the bit:

| `SPMS1_SCRIPT_VM` | `SPMS1_SCRIPT_VM` | File | Flash | RAM | A note, on or off |
| :-- | :-- | :-- | --: | --: | --: |
| `..._NONE` (the default) | `c` | "spms1_phrase_c.c" | under 1 KB | under 0.1 KB | about 50 instructions |
| `..._MRUBYC` | `mrubyc` | "spms1_phrase.rb" on mruby/c | 39 KB | 48 KB (32 KB of it the VM's memory) | about 10,000 |
| `..._MRUBY` | `mruby` | "spms1_phrase.rb" on mruby | 210 KB | 129 KB (128 KB of it the VM's memory) | about 10,000 (60,000 with a GC) |

(On the RP2350, from the sketch's ELF in an emulator; not measured on the device.)

- In the simulators: `sh sim_render/build.sh` (or "sim_spinel/build.sh"; `SPMS1_SCRIPT_VM=mrubyc` before it for another), then `--test-phrase`
- In SPMS-1 Web: `node spms1_web_build.js` (with `SPMS1_SCRIPT_VM` as well), then `Spms1WebSynth.setPhrase(true)` in the console of the browser
- It is for tests, not in the sketch, where a program is in C++, in `loop()` of "spms1.ino", or a script in Ruby (see "Scripts in Ruby" below).
- mruby/c and mruby take the same script and the same bytecode, with the class `SPMS1` of the gem
  ("picoruby-spms1_type2/mrblib/spms1.rb", on "spms1_synth_ruby.c")
- `sleep_ms` gives the time back, by stopping the VM between two instructions (on mruby, by its gem mruby-task), and `spms1_script_run`, which the host calls over and over, resumes it once the time has come
- mruby is in "spms1/src/mruby", as its amalgamation (two files), made by `sh mruby_mcu/update.sh MRUBY_FOLDER` of
  mruby 4.1.1, with the settings of "spms1_mruby_config.h" and the gems of "mruby_mcu/build_config.rb"
- After a change to "spms1_phrase.rb" or the class of the gem, run `sh spms1/script_gen.sh`
  (mrbc from mruby 4.x on the PATH, or `MRBC=...`; 4.1.1 made the one kept): it writes the bytecode,
  "spms1/spms1_phrase_bytecode.c", kept here so that a build needs no mrbc
    - mrbc is the compiler of [mruby](https://github.com/mruby/mruby), from Ruby to the bytecode. Built from the source,
      as the GitHub Actions workflow does on Linux, with Git, Ruby (with rake) and a C compiler:

      ```
      git clone --depth 1 -b 4.1.1 https://github.com/mruby/mruby.git
      cd mruby
      rake
      ```

      then, from "spms1_type2", `MRBC=<mruby folder>/build/host/bin/mrbc sh spms1/script_gen.sh`
    - On macOS, `brew install mruby` has mrbc (4.1.1 as of December 2026). For Windows, mruby's releases are of the source; the
      package of MSYS2 is 3.4.0 (as of December 2026), whose bytecode is of an older format than mruby/c reads here
      (RITE0400, of mruby 4.x). Only the build on Linux has been tried
    - On Windows, build mrbc inside WSL, as on Linux (e.g. on Ubuntu, `sudo apt install git ruby rake build-essential` first),
      and run `script_gen.sh` there too, from "spms1_type2" of the same checkout (e.g. under "/mnt/c/"): no mrbc for
      Windows itself is needed, as Spinel is found inside WSL too (see "sim_spinel" above)
- mruby/c is vendored in "spms1/src/mrubyc" (its README says which commit, and what is changed:
  the settings at the top of "vm_config.h", and "hal.h"). After updating it, run
  `ruby mrubyc_mcu/mark_ram.rb`, which marks again the functions of mruby/c that a script runs on core 0
  (`MRBC_RAM_FUNC`) to go in RAM on the device, for when it is used there: from the flash they go through the
  XIP cache that core 1 shares, and core 1's `max` grew by about 17 us with the MIDI handlers of v0.16.0; in RAM, by
  about 6 us


## Scripts in Ruby

A script in Ruby of the user, on mruby/c or mruby, plays the synth and takes the MIDI, in the Script tab of the editor and, the same
script, on core 0 of the device.

- `SPMS1_USE_SCRIPT` in "spms1.ino" turns it on (the default) or off, for a program in C++ alone. It runs on core 0; Debug Print adds `script`, 0 while it runs, and
  its longest call in us, and the last line that it printed
- The classes: `SPMS1` ("picoruby-spms1_type2/mrblib/spms1.rb"), and `SPMS1::MIDIIn`, `GPIO`, `ADC`, `PWM`, `I2C`, `UART`, `Time` and `Machine` ("spms1/spms1_script.rb",
  on "spms1_script.c"). The names of all but `SPMS1::MIDIIn` are those of PicoRuby; they have a part of its methods. The classes are compiled with each script
- `SPMS1.new` chooses the audio output, I2S or PWM Audio, and its pins (see "picoruby-spms1_type2/README.md"); without `audio`, it is that of the sketch. The sketch has
  both (`SPMS1_PWM_AUDIO_BY_CONFIG`), and `SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S` is which one is its own
    - A script that asks for another one changes it while the synth runs (`spms1_set_audio`): core 1 waits meanwhile, between two buffers
    - After a power-on, it is the `SPMS1.new` of the script that starts the synth, and no pin of the audio is driven before. So a script
      without it makes no sound, also once it has stopped. Without a script, the sketch starts the synth, with its own output
    - A pin that the script has taken, or UART MIDI, is refused, with an exception. So make it before the GPIO and so on
- `SPMS1::MIDIIn.new` takes over the MIDI of all the inputs, with Clock, Start, Continue and Stop, and the script passes it on to the synth. SysEx, NRPN and RPN, and the Channel Mode
  messages still go to the synth by themselves, and so does everything once the script has ended. Until a script calls `SPMS1::MIDIIn.new` or `UART.new`, Note On
  does not go to the synth: there is no sound without starting the MIDI
    - `read` gives the notes, the CCs, Program Change, Pitch Bend, Aftertouch, and Clock, Start, Continue and Stop: these the script can change, drop or add to
    - It does not give SysEx, NRPN and RPN (CC#6 and CC#98-101), nor the Channel Mode messages (CC#120-127, as All Notes Off). The editor edits the patch by SysEx and NRPN, so it works
      whatever the script does
    - To handle these too, take UART MIDI with `UART`, which gives every byte as it is; the script then finds the messages by itself
    - A script changes the patch with `synth.nrpn(msb, lsb, value)` and `synth.control_change(number, value)`
    - The synth plays on MIDI channel 1, and `read` gives the messages of all the channels. To play it on another, here `RX_CHANNEL = 2`, have the script change the channel, and leave
      the MIDI Channel of the editor at 1. What `read` does not give, All Notes Off for one, stays on its own channel:

      ```ruby
      while message = midi_in.read
        status, data_1, data_2 = message
        if status < 0xF0
          next if (status & 0x0F) != RX_CHANNEL - 1  # drops the other channels
          status &= 0xF0                             # to channel 1
        end
        synth.message(status, data_1, data_2)
      end
      ```

- `UART.new(baudrate: 31_250)` takes UART MIDI: its input goes to the script alone, as raw bytes, and what the script writes goes to its output.
  USB MIDI still goes to the synth (or to `SPMS1::MIDIIn`). `baudrate` is from 1200 to 115200, and 9600
  without it, as in PicoRuby: MIDI needs `baudrate: 31_250`. It stays once the script has ended
- `I2C#read` with bytes to write first, `i2c.read(address, 1, register)`, has no STOP between the two (a repeated START), as in PicoRuby. For a part that needs
  the STOP, as Unit 8Angle may, call `write` and then `read`
- Which of the two: either starts UART MIDI, and one is enough
    - `SPMS1::MIDIIn`, which only SPMS-1 has, takes both USB MIDI and UART MIDI, a message at a time as `[status, data_1, data_2]`. It has no output. For a script that
      changes what is played, or adds to it
    - `UART`, as in PicoRuby, takes and sends the raw bytes of UART MIDI alone. For a synth on MIDI OUT, and for a script that is to run on PicoRuby too
    - With both, the input of UART MIDI goes to `UART`, and USB MIDI to `SPMS1::MIDIIn`
    - Call `read` often, until it gives `nil`, with short sleeps between (`sleep_ms 1` to `10`). When a script leaves 128 messages unread in `SPMS1::MIDIIn`, the MIDI inputs
      wait, the editor with them, until it reads again. UART MIDI cannot wait: what does not fit is lost, after about 0.2 seconds of MIDI at its full rate, and a note may stay on.
      If a script never reads, power the device off and on, and send another one, or "Clear Device", before you play
- While a script runs, it is `SPMS1::MIDIIn.new` or `UART.new` that starts UART MIDI, on GP4 (TX) and GP5 (RX), or on the pins told: `SPMS1::MIDIIn.new(txd_pin: 12, rxd_pin: 13)`.
  A script with neither has GP4 and GP5 free, also once it has stopped. Without a script, the sketch starts UART MIDI, on its own pins
    - So with such a script, another one can only be sent by USB
    - With `SPMS1::MIDIIn.new` alone, it is at 31250, the baud rate of MIDI. The pins and the baud rate are the same for both classes: after `UART.new`, `SPMS1::MIDIIn.new` keeps those told there
- In the editor: compiled by mrbc of mruby 4.1.1, and run by the mruby/c of the sketch, both in WebAssembly
  ("web/spms1_web_script_*"). Knobs, buttons, LEDs, and Unit 8Angle and Unit ByteSwitch of I2C stand in for the parts
- On the device: "Send to Device" sends the bytecode by SysEx ("spms1_script_loader.c" has the messages), which core 0 checks (CRC-32, and the
  version of what a script can call, `SPMS1_SCRIPT_VERSION`), writes to the flash, and runs, from each power-on too
    - One script, of up to about 32 KB, in the 32 KB below the programs that Save keeps. The synth plays on as it is written
    - The script stops while a new one is received, as the memory of the VM takes it. One that does not come whole is dropped after 3 seconds, and the
      one kept runs again
    - A timer has the script give way to the MIDI every 2 ms, and one that runs out of memory only stops, so that another can always be sent, or
      the one kept be erased ("Clear Device")
    - If the device crashes while a script runs, or one goes on in C for 10 seconds, it starts again without the script, which stays in the flash and runs again
      from the next power-on. Until then, the audio and UART MIDI do not start, as what the script had on the pins is not known: USB MIDI takes another
      script, or "Clear Device"
- Without the editor: put the file that "Save .c" saves in place of "spms1/spms1_script_bytecode.c", uncomment `SPMS1_RUN_BUILT_IN_SCRIPT`
  in "spms1_script_vm.h", and build. It runs while no script is kept in the flash. The one here is of "spms1_script_default.rb", which passes
  the MIDI on as it is; `sh spms1/script_gen.sh` writes it, with the one of the phrase
- The VM on the device is mruby/c, or mruby, with `SPMS1_SCRIPT_VM_MRUBY` as the `SPMS1_SCRIPT_VM` of the sketch in "spms1_script_vm.h". The scripts, their bytecode and
  the classes are the same, and so is "Send to Device"

  | | mruby/c (the default) | mruby |
  | :-- | --: | --: |
  | Flash | 54 KB | 220 KB |
  | RAM | 64 KB | 154 KB |
  | Memory for scripts | 32 KB | 128 KB |
  | Used of it by one that only sleeps | 6 KB | 49 KB |
  | PRMC-1 (type-9) + SPMS-1 | 16 KB | 67 KB |

    - mruby has more of Ruby, and scripts with many names or long methods, which mruby/c does not take, run on it
    - mruby cannot stop in a block that C calls, as that of `Array#sort` or `Array.new`: a `sleep_ms` there waits after it, and one that goes on
      for 10 seconds is a crash. mruby has a stack of its own (16 KB), and going over it is a crash too
    - The browser runs mruby/c
- The hardware is in "spms1_script_port.c". A pin that the sketch uses is refused, with an `ArgumentError`


## Adding a Module

The synth is built as a framework, and its sound is the modules on it:

- "spms1/spms1_framework.rb": what any synth on this base shares -- the functions the host provides
  (`Spms1::C`, implemented by "spms1_synth.cpp" and every simulator), the conversions from MIDI to the
  values a module takes, and the rules below
- "spms1/spms1_main.rb": the loop that runs a patch -- the run order, the routing, the CCs and the
  dispatch -- most of it written by patch_gen
- "spms1_patch.yaml" and "patch_gen": every number of the patch, and the wiring of each module
- The modules ("spms1_osc.rb" and the rest): a class each, knowing nothing of MIDI or of the patch

A module is added without writing anything in the loop:

1. Write its class in "spms1", in a file named after it: "spms1_" and the class name in snake
   case, as `EnvGen` is in "spms1_env_gen.rb". "spms1_amp.rb" is the smallest to start from. The
   class has:
    - `initialize(sample_rate)`
    - a setter for each parameter, called once a buffer with the value its source holds: unipolar
      0.0..1.0 or bipolar -0.5..0.5, as the parameter is marked in the YAML. It clamps the value
      and keeps it as a target
    - `process(control_tick, input, ...)`, called once a sample with its inputs, in the order the
      YAML lists them, returning its main output. `control_tick` is true every 4th sample, the
      same samples for every module: the parameters are smoothed toward their targets there, with
      `Dsp.smooth`
    - a method for each further output, read just after `process`
2. Add it to "spms1_patch.yaml", each item where it belongs in its list. Every list is numbered
   in its order, from 0 (from 1 for the modules) with no gaps, as patch_gen checks;
   `ruby patch_gen/spms1_patch_gen.rb --renumber` numbers them again after an addition:
    - under `modules`: its id, its `class`, and `process`, the keys of its inputs in the order
      `process` takes them
    - under `signals`: a slot for each output, with `module` and `output`, and `get`, the method
      that reads it, for each output but the one `process` returns
    - under `inputs`: an entry for each input
    - under `controls`: an entry for each parameter, with `set`, its setter
    - each key is its label in capitals, with `_` between the words ("Pitch Mod 1 Pol" is
      `PITCH_MOD_1_POL`), as patch_gen checks too
    - in `default_order`, where the default patch is to run it; the modules are numbered in this
      order
3. Run `ruby patch_gen/spms1_patch_gen.rb` (with `--renumber`) and regenerate "spms1/spms1_main.c"
   (`sh sim_render/build.sh`), then listen (a render with a patch file that routes it) and
   measure (`sh sim_load/estimate.sh`)

patch_gen writes the `require_relative` of the module's file, its instance, the reads of its routing and its CCs, the calls to its
setters and its `when` in the dispatch into "spms1/spms1_main.rb", as plain straight-line Ruby, the
same as it would be written by hand, so Spinel compiles it to the same: a module costs what its
own code costs and no more. The parameters' part of it -- their sources, the CCs and the setters,
once per buffer -- goes into a function of its own, `spms1_apply_parameters`, which
"spms1/spms1_parameters.h", written by patch_gen too, declares out of `Spms1.process_buffer` (`noinline`), in
RAM and flattened itself: inlined into it, as its `flatten` would have it, what it holds
in registers crowded the per-sample loop, which ran longer for every parameter added. The editor and the NRPN tables of "spms1_patching.md" and "spms1_patching.ja.md" take it up as well.

### Writing a Module

A buffer should take about the same time whatever comes: what "sim_load" measures, every module
running, is meant to be the longest a buffer takes, whatever patch, CC or note comes. A module
keeps to that as far as it can:

- The same work every sample and every buffer, whatever the values: work out each parameter's
  coefficients every buffer or every control tick, never only when it changes
- No branches on values: clamp with `Dsp.clamp(x, 0.0, 1.0)`, one `vmaxnm.f32` and one
  `vminnm.f32` on the device (spms1/spms1_dsp.h), and take the larger of a value and zero with
  `C.float_max(x, 0.0)`. Nested ternaries, `(x < 0.0) ? 0.0 : ((x > 1.0) ? 1.0 : x)`, and the
  `x + x.abs` they once were built from take more: replacing them all made a buffer about 105 us
  shorter (emulated Cortex-M33), with the same output bit for bit. A branch on `control_tick` is
  fine, every module taking it on the same samples, all of which the measure includes. Whether
  any other ternary becomes a select is GCC's decision, though (see "Checking the Generated Code"): one choosing between two values it has to
  load, such as two instance variables, may come out as a branch, while one choosing between two
  literals and multiplying by the result does not (as Amp's limiter picks its rate). Even that
  is not certain: the oscillators' phase wraps, `x -= (x < 1.0) ? 0.0 : 1.0`, come out as a short
  branch over the subtraction in the current build, so a buffer varies by up to about 510 cycles
  (3.3 us, 0.3%) with where in their cycles the phases are: most at low notes, whose cycles are
  longer than a buffer, so that a buffer can fall wholly on one side of a wrap or the other, and
  least at high notes, whose buffers each hold many cycles; the maximum is still what the estimate
  gives as its max (`--note`, with `--buffers 40` to see enough of them). Written otherwise (`x -= x.to_i.to_f`, or with GCC's branch guesses
  turned off) they stay the same every buffer but cost 46 us or more, so they are left as they are
- Curves from lookup tables with linear interpolation, worked out once in the class, not library
  calls (`Math.sqrt`, `Math.exp` and the like), whose time depends on the input
- Nothing allocated while playing: make every array in `initialize`
- What a sample reads and writes by an index in the host's memory (spms1/spms1_dsp.h), not in an Array, whose every access
  checks the index and the frozen flag: a table is made in an Array, copied by `Dsp.set_table`, and read by
  `C.get_table`; a delay line has functions of its own. With all of them in Arrays, a buffer took about 110 us more (estimated).
  Every index is masked to a size of a power of 2, so one out of range wraps around rather than raises
- Literals rather than named constants in the per-sample and per-buffer code: Spinel emits a named
  Integer or Float constant as a runtime global, loaded each time it is read, and a check against
  it is not folded away
- A state that decays toward zero through `Dsp.flush_tiny`, so that it lands on zero rather than
  sinking into the denormals
- If Spinel leaves something untyped and boxes the arithmetic, a type seed in "spms1/sig" fixes it
  ("spms1/sig/spms1_dsp.rbs" says how)

Branchless is the aim, not a rule kept to the last instruction: what comes out depends on the
compiler, and a branch that is rare or cheap is left as it is (as the end of the limiter's hold
block, once every 25 ms). So the time of a buffer can move a little with the values, and its worst
case can be a little over what "sim_load" measures; the margin left under the buffer is for that.


## Load Estimate

"sim_load" estimates how much of each audio buffer the synth takes on the Raspberry Pi Pico 2, without
the board: `sh sim_load/estimate.sh [--profile]` builds the sketch with arduino-cli, as the GitHub
Actions workflow does, and runs its synth (`Spms1.process_buffer`) in an emulator of the Cortex-M33 (Unicorn), counting
the instructions between `start_debug_measure` and `stop_debug_measure` -- the span Debug Print
measures on the device -- with the default patch and a note held.

- It prints the instructions per buffer, which are exact for the code as built, and the cycles and
  the time at 150 MHz (`--mhz F` for another clock) against the 1333 us a buffer of 64 samples lasts at 48 kHz, which come from a
  first-order cost model and are an estimate (see `cost` in "sim_load/spms1_load_estimate.py")
- `--program-load` also counts a Program Change's `load_program_patch` (above), once, after the buffers
- `--profile` lists the functions the cycles go to; `--modules` the load of each module (below), from
  the debug info of the ELF and the run; `--lines N` the N source lines that take the most, the .rb
  lines Spinel's `#line` directives name, a runtime header's line (an Array access, a bus read) told
  by the .rb line it is inlined at; `--elf FILE` estimates an ELF built elsewhere, from another
  commit say, so two versions can be compared; `--help` shows the rest
- `--patch FILE` and `--score FILE` play what sim_render plays: a patch as MIDI bytes in hex, applied
  before the first buffer, and MIDI at times in seconds, each applied before the buffer it falls in,
  written into the tables the MIDI handlers fill; `--per-buffer` prints each buffer. With
  more buffers (`--buffers 60`) they show how far a buffer moves with the values: the files in
  "sim_load/scenarios" hold Mixer 2 at its limit, the limiter off, the modulations at the top, a
  self-oscillating filter, the delay at its shortest, and a note every 10 ms with glide and bend
  (`--gate 0`). Over 60 buffers at v0.6.1, every one of them stays within 192008 to 192826 cycles
  (1250 to 1255 us), the default patch within 192113 to 192750 (with a note held at 36, 69 or 96,
  within 192008 to 192750): no more than about 0.5% apart, nothing in them branching on a value
  (the limiter off takes exactly the cycles of the limiter on), and what moves a buffer at all is
  the oscillators' phase wraps (see "Writing a Module")
- `--check sim_load/reference_i2s.txt --buffers 20 --skip 6` runs all of core 1, with the audio output, and compares it with an I2S build that
  was right on the device: the words written to the output's ring and the writes to the registers must be the same, and the load at most
  20 us more. GitHub Actions does so for the sketch and "pico_sdk". It does not run core 0 (USB, UART) nor the PIO and the DMA
    - When it fails for a change that was meant, look at what it prints, and check the build on the device; then write the file again, with
      `--update` in place of `--check`, in the commit of the change
- Needs Python 3 and `pip install unicorn capstone pyelftools numpy`, installed by you and not shipped
  here: Unicorn's Python binding is under the BSD license and its emulator under the GPLv2, Capstone
  and NumPy under the BSD license, and pyelftools is in the public domain

The estimate of the latest version, replaced at each release (the earlier ones are in the history of
this file; the default patch, at 150 MHz, of 1333 us); a buffer takes about the same with a note held
or not, as the modules are meant to:

| Version | Note held (avg / max) | No note (avg / max) |
| :-- | --: | --: |
| v0.18.0 | 194017 / 194342 cycles, 1293 us (97%) | 193847 / 194042 cycles, 1292 us (97%) |

Putting a program back at a Program Change (`--program-load`, once, while silent, outside the buffer's span): v0.18.0
5784 instructions, 9255 cycles, 62 us.

The estimate is above Debug Print on the device, by about 10%, so the tables here are not what a buffer takes on the device;
`underruns` there (0 at all of these) says whether one runs over:

| Version | Estimate (avg) | Device, I2S (min / max) | Device, PWM Audio (min / max) | Max, I2S, of 1333 us |
| :-- | --: | --: | --: | --: |
| v0.18.0, at 150 MHz (and v0.17.0; 153.6 MHz in the rows below) | 1293 us | - | 1155 / 1162 us | 87% (PWM Audio) |
| v0.17.0 | 1295 us | 1155 / 1161 us | - | 87% |
| v0.16.0 | 1358 us | - | - | - |
| v0.15.0, v0.15.1 | 1358 us | 1232 / 1238 us | - | 93% |
| v0.14.0 | 1317 us | - / 1188 us | - / 1197 us | 89% |
| v0.13.0 (494e0f1, on the way to it) | 1317 us | 1192 / 1196 us | - | 90% |
| v0.12.0 (f1d96c6, on the way to it) | 1316 us | 1185 / 1190 us | - | 89% |
| On the way to v0.12.0, with all of the filters' coefficients every sample | 1388 us | 1244 / 1248 us | 1241 / 1247 us | 94% |
| v0.11.0 | 1270 us | 1133 / 1136 us | - | 85% |
| v0.9.0, v0.10.0 | 1248 us | 1121 / 1124 us | 1122 / 1127 us | 84% |
| v0.7.0 | 1290 us | 1149 / 1153 us | - | 86% |
| v0.6.1, v0.7.1, v0.7.2 | 1250 us | 1119 / 1122 us | - | 84% |
| v0.5.0 | 1240 us | 1108 / 1112 us | - | 83% |

The load is to stay at about 90% on the device (1200 us of 1333 us), leaving room for what
the device adds now and then (core 0, the interrupts, the writes to the output): as the device takes
about 10% less than the estimate, that is about 100% in the estimate (1333 us), against which a change
that adds to the load is checked. v0.18.0 is under it, and leaves
about 170 us (13%) on the device (v0.16.0 was a little over it).

`max` cannot go up to 1333 us: it leaves out the writes to the output, which core 1 does after each buffer.

| | I2S | PWM Audio (GP28 and GP27) |
| :-- | --: | --: |
| Outside `max`, a buffer (estimate) | about 35 us | about 95 us |
| The limit of `max` | about 1300 us | about 1240 us |
| **The target of `max`** | **up to 1200 us** | **up to 1200 us** |

Over the target, see what added the load. Over the limit for long, the output runs out of samples, and `underruns` goes up.

The load of each module, by `--modules` (the same version, a note held): "own" is
the cycles of its methods (process, its outputs, smooth_parameters), and "with common" adds its share
of the common part, the bus reads of its inputs and writes of its outputs and the dispatch of the run
order, split evenly; the common part left is the loop of the samples, the output, MIDI, and the CCs:

| Module | Own | With common |
| :-- | --: | --: |
| Filter 1 | 11.0% (147 us) | 12.9% (172 us) |
| Filter 2 | 11.0% (147 us) | 12.9% (172 us) |
| Delay 1 | 5.7% (76 us) | 12.1% (161 us) |
| Osc 2 (with Sync) | 9.4% (125 us) | 11.0% (146 us) |
| Amp 1 (with the Distortion) | 7.7% (103 us) | 8.9% (119 us) |
| Osc 1 | 6.1% (81 us) | 7.6% (101 us) |
| Chorus 1 | 6.5% (87 us) | 7.4% (99 us) |
| LFO 1 | 4.3% (58 us) | 5.6% (75 us) |
| Pitch 1 | 2.4% (32 us) | 3.6% (48 us) |
| Mixer 1 | 1.6% (22 us) | 2.9% (38 us) |
| Mixer 2 | 1.6% (22 us) | 2.9% (38 us) |
| Noise 1 | 2.0% (27 us) | 2.8% (38 us) |
| EG 1 | 2.0% (27 us) | 2.7% (37 us) |
| EG 2 | 2.0% (26 us) | 2.7% (35 us) |
| The common part left | | 1.0% (14 us) |

(About 60 us of what was in the common part left before v0.17.0, such as the loop of the samples, is now counted with the common
part of Delay 1; the sum is right, but the split is not.)


## Aliasing Measurement

"sim_aliasing" measures the aliasing of the synth with sim_render, and keeps the latest measurement in
[sim_aliasing/README.md](sim_aliasing/README.md): `sh sim_aliasing/spms1_aliasing.sh [--no-spinel] [DIRECTORY]`
renders single notes of the default patch, made steady by CCs, with Saw, Pulse, and a sine (Osc 1's sub), at a few
values of Cutoff, Filter 2 Resonance, Drive, Mode, and Amp Distortion, and prints the inharmonic part of the output
in tables, against the whole output and as it is; with the "spms1_type2" of another version (a worktree of a tag),
that one's too, to compare.

- In short (v0.13.0), the aliasing is low enough in almost all cases: -55 dB or lower below 5 kHz (heard the most),
  the filters adding next to nothing by themselves (a sine -78 dB or lower), and a high Drive about the same as v0.10.0 or lower;
  the exceptions are a level past the hard limits, the sync at a high note, and an audio-rate modulation of a pitch by a patch (below)
- The higher values are the oscillators' own above 12 kHz (PolyBLEP keeps less back there), passed by a high cutoff, HP, or BP,
  or against a very low output (a note far above a low cutoff: as it is, about -115 dBFS or lower)
- Amp Distortion (ADAA): a sine -87 dB or lower below 5 kHz with any Distortion; Saw -55 dB at the most (124)
- The oscillators alone: -65 dB or lower below 5 kHz up to C8 (with the sync, more at a high note: -58 dB at C7 a fifth up, -51 dB at C8 +19 semitones),
  and more above 12 kHz the higher the note (PolyBLEP); the hard limits: Filter 1's output clip driven 6 dB over -42 to -51 dB below 5 kHz,
  and the sum of Mixer 2 over 1.0 -57 dB or lower
- The self-oscillation: its 3rd harmonic folding back -88 dB or lower, as it fades out at a high cutoff; an audio-rate modulation
  by a patch: on a cutoff, -82 to -69 dB below 5 kHz since v0.12.0, the filters reading their Mod Ins every sample (-35 to -23 dB
  before, read every fourth, which folded back about 12 kHz), and on a pitch, an exponential FM, inharmonic as it moves the pitch off the note


## GitHub Actions

"SPMS-1 (type-2) Build (UF2 and Web)" in "../.github/workflows/spms1-type2.yml", run by hand
("Run workflow" in the Actions tab, e.g. at a release); every run does all of the following:

- UF2: compiles "spms1/spms1.ino" for PWM Audio and I2S with Arduino-Pico 6.5.0, and keeps the
  UF2 files as an artifact
- SPMS-1 Web: builds and tests "spms1_web_synth.js", and keeps it as an artifact
- Simulators: builds "sim_spinel" and "sim_render" on Linux, macOS and Windows, renders, and compares
  the renders with CRuby on Linux: the default patch, the example score with and without the example
  patch, and the programs' score ("sim_render/examples/score_programs_example.txt": Save, and
  Program Change back, to a program not saved, in a row, to one cleared, and to the factory one). On Linux it first checks that the files generated from
  "spms1_patch.yaml" are up to date ("patch_gen/spms1_patch_gen.rb --check"), that the bytecode of the phrase is what
  mrbc (mruby 4.1.1, built and cached) makes of "spms1_phrase.rb" and the class of the gem ("spms1/script_gen.sh"), and that "mrubyc_mcu/mark_ram.rb"
  has nothing more to mark. On Linux it also checks that every function and variable of the
  runtime has the same type wherever it is declared ("spinel_mcu/lto_type_check.sh"): a function
  declared with float on one side and double on the other goes unnoticed otherwise, which the
  runtime is prone to, made float for the MCU through `sp_float`
- Spinel: builds the release the README names ("Release:" under Spinel) and checks that "spms1_main.c" is what it makes of the .rb files,
  and that the runtime files are the release with "spinel_mcu/spinel_mcu.patch" applied (see below)
- With "commit_package" checked, and when all of the above pass, the UF2 files ("bin") and
  "spms1_web_synth.js" are committed on the selected branch (not if the sources were changed after
  the build, nor if nothing changed)


## Release

Basically, a release goes as follows (the dates in JST):

1. Check it on the device, with PWM Audio and with I2S
2. Gather the main changes of the version in "CHANGELOG.md", newest first, and put them in order, for one who uses the synth: what
   matters most first, one item for a change however many commits it took, the details left to the documents, and what is for
   development last. Check each item against the version as it is, and the documents ("README.md", "README.ja.md", and
   "spms1_development.md" and its Japanese version) for what is new, changed or removed
3. Change the version in the first lines of "README.md" and "README.ja.md", in the editor's
   `<span class="version">`, and in "spms1_midi_chart.md" with its Date (at every release, even if
   the MIDI implementation is the same)
4. Estimate the load (`sh sim_load/estimate.sh`, with a note held and with `--gate 0`, and
   `--modules`), and replace the tables under Load Estimate with them;
   if the sound of the oscillators, the filters, or the amp's distortion changed, also measure the aliasing
   (`sh sim_aliasing/spms1_aliasing.sh` with the worktree of the last release), and replace the tables (and the results) in
   "sim_aliasing/README.md"
   If the default patch or the numbering changed, save "patches/Bass_Lead-spms1_type2.json" (Recall Factory #8) and "patches/Initial-spms1_type2.json" (Init) again from the editor, and the factory programs, from #8, as the presets of "patches/Factory_Presets-spms1_type2.json"
   (Init, then Save in the Patch panel)
5. Commit as "type-2: Version X.Y.Z"
6. Run the workflow (above) on develop with "commit_package", for the UF2 files and SPMS-1 Web
7. Merge develop into main by a pull request, "type-2 vX.Y.Z"
8. Make the folder "spms1_type2" of main an archive, "SPMS-1-type-2-vX.Y.Z.zip" (the files in the repository only,
   with the UF2 files, the editor and SPMS-1 Web):
   `git fetch origin && git archive --format=zip -o SPMS-1-type-2-vX.Y.Z.zip origin/main spms1_type2`
9. Publish a release on GitHub (Releases, "Draft a new release"): the tag "type-2-vX.Y.Z", created on publish on
   main (the merge commit), the title "SPMS-1 (type-2) vX.Y.Z", the version's changes from "CHANGELOG.md" ("#9" as "#&#8203;9", or it links to an issue) and a
   few lines on what the archive holds (the UF2 files in "bin", "spms1_editor.html", "README.md"), and the
   archive attached. Each type of SPMS-1 has a version of its own, so the tag names its type
   (`git tag -l 'type-2-*'` lists those of type-2); for a release of another type, "Set as the latest release" is
   left to the type that is to show as the latest

- For the maintainer: after a release, update SPMS-1 (type-2) Editor and SPMS-1 (type-2) Web on the official page
  ([risgk.github.io](https://github.com/risgk/risgk.github.io)): copy "spms1_editor.html", "spms1_web_synth.js" and "spms1_web_script.js" of main
  to "midi-synthesizer-spms-1/spms1_type2" there, and the development version too, "spms1_editor_dev.html" (the copy
  with "spms1_web_synth_dev.js" and "spms1_web_script_dev.js" in place of "spms1_web_synth.js" and "spms1_web_script.js") and those two files (not needed
  for a fork). Then mark the files that each editor loads: `node web/spms1_web_stamp.js <the editor there>`


## Where It Departs from Ruby

The synth runs as Ruby says, CRuby included (see "sim_cruby"), but for what the MCU cannot afford.
Each of these is made in one place and named there, and no other change to Spinel or its runtime
alters what a program does:

- Float is a 32-bit float, not a double, the RP2350 having a single-precision FPU only:
  Spinel's `SP_USE_FLOAT32`, which "sp_types.h" makes 1 here (through
  "spinel_mcu/spinel_mcu.patch"). Results differ from CRuby's by the precision; sim_cruby's
  comparison allows for that. Without it, every Float operation would be done in software
- Integer `+ - *` wrap at the width of a pointer, 32 bits on the RP2350, rather than growing into a
  Bignum, as `spinel --int-overflow=wrap` builds them (`SP_INT_OVERFLOW_MODE_WRAP` in
  "spinel_rt_mcu_head.h"). The synth's integers are indices and counters far inside 32 bits.
  Without it, the checks are about 8% of the instructions of the per-sample code
- What needs an OS fails as on a system without one: Spinel's newlib port (below) answers the
  calls the board leaves out (files, processes, sockets, ...) with ENOSYS, so that `File.open`
  raises `Errno::ENOSYS`, and builds the runtime without signals. Its tables are sized for SRAM:
  past 256 GC roots, the rest are kept on the heap, which nothing may allocate from while the synth
  plays; sim_render reports it (see "sp_gc.h")


## Updating Spinel

The runtime files in "spms1" are all of Spinel's `lib` (and `lib/regexp`) of the release the
README names, with Spinel's newlib port for the device (below), in the form the Arduino build takes,
which `spinel_mcu/update.sh` writes (see there), and the changes for the MCU kept in two places:

- "spinel_rt_mcu_head.h" and "spinel_rt_mcu_cold.h": what the MCU adds -- the
  section and the pragmas of the synth core, Integer arithmetic without the overflow check
  (`SP_INT_OVERFLOW_MODE_WRAP`, as `spinel --int-overflow=wrap` builds it), and, at
  the end of "spinel_rt.h", what binds the generated code to the runtime and the
  sketch's "spms1_bus.h", "spms1_dsp.h", "spms1_midi_read.h" and "spms1_parameters.h".
  "spinel_rt.h" carries only an `#include` line for each
- "spinel_mcu/spinel_mcu.patch": what is changed in Spinel's own files -- in "sp_types.h", the
  newlib port's settings ("spnl/newlib/sp_newlib_config.h", which a Spinel build passes with
  `-include`) and `SP_USE_FLOAT32` made 1; Float#to_i (`sp_float_to_i_checked`, in "sp_alloc.h")
  with Spinel's test done on the bits and a raising call that does not return, the same answers
  at about 21 us of a buffer rather than about 76 (see there); in "sp_array.h", the slow read of
  a typed Array (`*_oget_slow`) declared pure, as it is, which keeps the reads around its call
  from reloading what they hold in registers (about 26 us of a buffer); in
  "sp_gc.h", the check for GC roots past its array, for sim_render; and "sp_newlib.c" built for the
  device only (`ARDUINO`), with the page size newlib's malloc asks for (the stand-in `sysconf`
  would otherwise take the place of newlib's own, and every allocation fail) and a `clock_gettime`
  for a newlib that declares it but has none (`_POSIX_TIMERS` 0, as Arduino-Pico's has). Each file
  it changes sits next to its released copy, "NAME.orig"
- "NAME_inc.h" for each "NAME.inc" (the tables and code the runtime includes, such as
  "sp_unicase_map.inc"): the same, under a name the Arduino build copies with the sketch, as it
  leaves .inc files behind. `spinel_mcu/update.sh` writes them, and the patch makes the runtime
  include them

Float is float, the RP2350 having a single-precision FPU only. Spinel's own switch
`SP_USE_FLOAT32` decides it for the whole runtime and the generated code: "sp_types.h" makes it 1
here, and 0 gives double, as Spinel has it by default, with the same results as CRuby. Spinel
spells a Float `sp_float`, its literals `SP_FLT(0.5)` and the constants of Float and Math
`SP_FLT_EPSILON`, `SP_FLT_PI` and the like, which are float with the switch (`0.5f`,
`FLT_EPSILON`), and "sp_float32_math.h" calls the float versions of the math functions (`sinf`), so
no `#define double float` and no `single-precision-constant` are needed. Spinel's
"docs/float32.md" lists what float changes beyond the precision. `Float#to_s`
prints the shortest digits that read back as the same float (`0.1`, `0.33333334`).

There is no OS under the synth. Its C library is newlib, and Spinel's own newlib port (`lib/newlib`,
see Spinel's "docs/newlib.md") gives what newlib leaves out of POSIX: headers, in "spnl/newlib"
(which the runtime reaches through "spnl/NAME.h": on the device, where `ARDUINO` is defined, the
port's, and in the simulators the computer's own), and in "sp_newlib.c" stand-ins for the calls a
board does not have, which fail with ENOSYS. So the whole runtime is built as it is, and the linker
drops what the synth does not use. The
simulators and SPMS-1 Web build the same runtime with the computer's C library, and on Windows with
Spinel's Windows port (`lib/win32`, see Spinel's "docs/windows.md"), which update.sh copies into
"sim_spinel/win32" as released.

A new release is taken on GitHub Actions, so it needs no particular OS:

1. Run "SPMS-1 (type-2) Try a Spinel Release" ("../.github/workflows/spms1-type2-spinel-try.yml")
   by hand on the branch, with the release's tag. It takes the release with
   `sh spinel_mcu/update.sh update TAG`, which copies its files in, applies the patch and names the
   release in README.md and README.ja.md; regenerates "spms1_main.c"; checks that types agree
   across the runtime ("spinel_mcu/lto_type_check.sh", see "GitHub Actions"); compares the renders with
   CRuby, which fails if the release makes the synth allocate while it plays or need more GC roots
   than there is room for; and builds the UF2 before and after, which stops if `sp_float` is no
   longer `float`. Nothing is committed: what it changed is kept as an artifact
2. Look at the summary of the run. "spinel_mcu/size_report.sh" compares the two builds: how much
   the synth core in RAM (`sp_Spms1_s_process_buffer`), the RAM and the flash grew, with a warning above 2%. A
   larger core runs more instructions a sample, which neither the sound nor the simulators show.
   Files the release adds to its `lib` (with the .inc files they include) are listed there too,
   copied in like the rest. The newlib port is there to make them build on the device; one that
   needs what the port does not give fails the UF2 build
3. Apply "spinel-TAG.diff" from the artifact at the top of the repository (`git apply
   spinel-TAG.diff`), commit it, and run the build workflow, whose Spinel job checks the result
   (`sh spinel_mcu/update.sh check`)
   (check as well that `sh sim_load/estimate.sh` prints `from the flash: nothing`, see Runtime)
4. A hunk that no longer applies is in the artifact as "NAME.rej", and the run fails; the diff holds
   everything else. Make the change by hand after applying the diff, and write the patch again with
   `sh spinel_mcu/update.sh save`, which needs only diff (Git Bash has it on Windows). Then run
   step 1 again on the branch
   - Only the device build shows what the newlib port does not give: the simulators build the
     runtime with the computer's C library

The workflow can be run only once it is on the default branch, as GitHub runs a manual workflow
from there; it then runs on whichever branch is chosen.

To change a runtime file further, copy it to "NAME.orig" first if it has none, edit it, and
`sh spinel_mcu/update.sh save`.

The scripts can also be run locally, from this folder: `sh spinel_mcu/update.sh update TAG`,
`sh spinel_mcu/update.sh check` (both with `--spinel DIR` to take Spinel from a checkout instead of
cloning it), and `sh spinel_mcu/size_report.sh BEFORE.elf AFTER.elf` (the .elf that
`arduino-cli compile --output-dir DIR` leaves in DIR). They need git, diff and GNU patch, and
size_report.sh the tools of the Arduino-Pico core. They are tested on Linux only; on Windows,
Git Bash has all of them, and on macOS, `brew install gpatch` adds GNU patch.


## Checking the Generated Code

What the compiler makes of a change to the per-sample path is worth looking at before flashing it,
and "branchless in Ruby" does not mean branchless in the binary -- the decision is GCC's, and it
depends on the whole function. Compile the
Spinel output on its own, from the sketch folder, "spms1":

```
arm-none-eabi-gcc -c -g -mcpu=cortex-m33 -mthumb -march=armv8-m.main+fp+dsp -mfloat-abi=softfp -mcmse -std=gnu23 -Os -DARDUINO -I. -o out.o spms1_main.c
```

The compiler ships with the Arduino-Pico core, under `packages/rp2040/tools/pqt-gcc`. `-DARDUINO`
has the runtime read the headers of Spinel's newlib port ("spnl"), as the Arduino build does.
Then `arm-none-eabi-objdump -d out.o` and count the conditional branches inside
`sp_Spms1_s_process_buffer`, and `arm-none-eabi-objdump --dwarf=decodedline out.o` to map an address back to the
line of Ruby it came from -- the generated C carries `#line` directives that point at the `.rb`
files, so the mapping survives all the way down.

Four things to know before reading the output:

- The `-Os` above is not what the synth is built with. "spinel_rt_mcu_head.h" carries
  `#pragma GCC optimize ("O3")`, which overrides whatever is on the command line for that
  translation unit. Passing `-O3` instead changes nothing, and neither does passing `-Os`
- The synth core is not in `.text`. The declaration in "spinel_rt_mcu_cold.h" puts it in
  `.time_critical`. To prove two builds are the same code,
  `arm-none-eabi-objcopy -O binary --only-section=.time_critical` on each and compare the bytes.
  A comment-only edit moves every `#line` in "spms1_main.c" and nothing else, and this is how to
  confirm it
- A standalone compile comes out about 200 instructions shorter than the linked firmware, because
  `flatten` pulls the sketch's own functions into the synth core when it is built for real.
  Differences between two standalone builds are reliable; absolute totals are not. Take those
  from the `.elf` the Arduino build leaves in its sketch cache
- A shape that compiles well in a test function may not survive inlining into the synth core, which
  is about 9000 instructions. Measure the change in the real file, not in a small one
