MIDI Synthesizer SPMS-1 (type-2) Changelog
==========================================

The main changes of each version, newest first, gathered before each release. The format may be
revised.

- Unreleased:
    - Not compatible, for patches: LFO 1's square swings about zero, -0.5 to +0.5 (0.0 to 1.0 before), on Out Square, on its Inv,
      and on Out, so that Wave does not move the middle of the swing
        - For the same sound as before, wire **Out Square Unipolar** and **Out Square Unipolar Inv**, new outputs, in place of
          Out Square and Out Square Inv
        - The programs saved in the device by v0.15.0 to v0.18.0, and the patch files, can still be read
    - Not compatible, for scripts:
        - `UART.new` without `baudrate` is at 9600, as in PicoRuby (31250 before): MIDI needs `UART.new(baudrate: 31_250)`
        - `I2C#read` with bytes to write first has no STOP between the two, as in PicoRuby. For a part that needs it, call `write`
          and then `read`
        - `PWM#update` and `I2C#bytes_of`, which were for use inside alone, are gone
    - Update the editor and the device together. The script kept in the device runs on, as it was compiled
    - **Scripts in Ruby are not a trial any more** (see "spms1_scripting.md", a new document on how to write one)
        - `UART.new` takes a `baudrate` of 1200 to 115200 (31250 only before)
        - The example "8Angle and ByteSwitch" starts and stops with the switch of Unit 8Angle
    - **The factory programs #10, HP-LP Lead, and #11, Fat HP-LP Lead**: Bass Lead (#8) and Fat Bass Lead (#9) with a high pass and a low pass in
      series, each of the second order (12 dB/oct)
        - The high pass is Filter 1, on CCs of its own: Cutoff on CC#48 and Resonance on CC#49 (see "Filter 1 and Filter 2" in spms1_patching.md)
        - The programs #2 and #3, while not saved, are these (Initial before)
    - **The synth in other programs is not a trial any more**: the API ("spms1_synth.h") and the gem ("picoruby-spms1_type2"),
      as in v0.18.0
- v0.18.0 (2026-12-28):
    - **Scripts in Ruby (trial)**: a script plays the synth, in the browser or on the device (see "Scripts in Ruby" in spms1_development.md)
        - The Script tab of the editor compiles a script and runs it with SPMS-1 Web, with knobs, buttons and LEDs on the screen. Among its
          examples are a phrase, in place of Auto Play (removed), and PRMC-1 (type-9) + SPMS-1
        - "Send to Device" sends the script by USB MIDI. The device keeps it in the flash, and runs it from each power-on; without one, it
          plays by MIDI as before
        - The classes are `SPMS1`, `SPMS1::MIDIIn`, and those named after PicoRuby's (GPIO, ADC, PWM, I2C, UART, Time and Machine)
        - The script chooses the audio output (I2S or PWM Audio, in both UF2 files now) and the pins of the audio and of UART MIDI
        - After a script that crashes the device, the audio and UART MIDI stay off until another is sent, by USB MIDI, or the next power-on
        - The UF2 files contain mruby/c for the scripts; mruby can be chosen in its place in a build (`SPMS1_SCRIPT_VM` in "spms1_script_vm.h")
    - **What a value comes to, in the editor**: in Hz, ms, dB, semitones and so on, in the tooltip of the value, and over the thumb of a slider
      while it is moved
    - **The favorites and the layout belong to the patch**: Save to Device keeps them in the synth, Get Patch puts them back, and Recall
      Factory puts on those of the preset. The programs saved before can still be read
    - **The factory program #9, Fat Bass Lead**: Bass Lead with Osc 2 and the sub oscillator mixed in; the program #1, while not saved, is
      this one (Initial before)
    - Fewer favorites in Bass Lead (#8) and Initial: 22 (49 before); the sound is the same
    - The editor does not run with older files of SPMS-1 Web that the browser kept
    - For development
        - The gem is now "picoruby-spms1_type2" ("picoruby-spms1" before): `require 'spms1_type2'`, and run "install.rb" again. It works with
          mruby and mruby/c without R2P2 too ("example/pico_sdk")
        - The sequencer is now called the phrase (`--test-phrase`, `--test-sequencer` before)
- v0.17.0 (2026-12-27):
    - Not compatible, for a modified sketch: `SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S` is now in "spms1_synth.h" ("spms1.ino" before),
      and `SPMS1_PWM_AUDIO_SUBPERIODS` is 1 or 5 (1, 2, 4 or 8 before)
    - **The RP2350 is not overclocked any more**: 150 MHz (153.6 MHz before), with I2S and PWM Audio
        - I2S: `SPMS1_KEEP_SYSTEM_CLOCK` 0 in "spms1_synth.h" sets it to 153.6 MHz as before (see README.md)
        - PWM Audio: 5 PWM periods a sample, a carrier of 240 kHz (4 and 192 kHz before)
    - **Lighter**: up to 1161 us of the 1333 us of a buffer on the device, 87% (1238 us, 93%, at v0.15.0)
        - The lookup tables, the limiter's and the delay's lines and the output buffer are plain memory of the sketch, not Arrays;
          the sound the same
        - The delay's lines in 16 bits (floats before): 64 KB less RAM; only the repeats differ, by about -85 dBFS at most
    - **The MIDI parsed and handled on core 1**, in Ruby compiled by Spinel with the synth ("spms1_midi_parser.rb" is new); core 0
      only passes the bytes on. mruby/c on core 0 and Arduino MIDI Library are not used by the sketch any more
        - USB MIDI and UART MIDI are merged by the message, and what a buffer does for MIDI is limited, so that a burst cannot
          take it over its time
        - Debug Print: `midi queue` and `clock` in place of `midi max` and `failed`
    - The synth on core 1 is not held up by core 0
        - It plays from RAM alone, with nothing read from the flash but for what a message such as Load, Save or Reset asks for
        - Save: the flash is written by core 0, and the synth runs on meanwhile; it is still taken only while Mute is on
        - Core 1 goes first where both cores access the same SRAM bank, and its modules are apart from its code
    - **The synth in other programs (trial)**, as options beside the sketch, which stays the basic one
        - An API, "spms1_synth.h", to use the synth from C or Ruby, by MIDI bytes; the sketch uses it too. `SPMS1_NO_SAVE` builds it
          without Save, and `spms1_flash_begin` and `spms1_flash_end` are for a program that writes the flash itself
        - Without Arduino, on the Pico SDK alone ("pico_sdk", see README.md): the same synth, with USB MIDI, UART MIDI and Save
        - A gem of PicoRuby and FemtoRuby ("picoruby-spms1"): the synth under R2P2, played by a Ruby script, with I2S or PWM Audio
          as the script chooses (`SPMS1.new(audio: :pwm)`)
    - **Auto Play (trial)**: a sequencer that plays a phrase, merged with the MIDI, in SPMS-1 Web and the simulators
      (`--test-sequencer`), and off in the sketch (`SPMS1_USE_TEST_SEQUENCER`): in C (the default), or in Ruby on mruby/c or mruby
    - Fixes: Dump (NRPN 117/6) asked by UART MIDI was not sent, and no Dump was, by USB MIDI either, until power-up again
    - For development: GitHub Actions compares the sound, the registers of the audio output, and the load with those of a build
      that was right on the device (`--check` of "sim_load"), and builds "pico_sdk" and the gem
- v0.16.0 (2026-12-25):
    - Not compatible:
        - Reset (NRPN 117/1) and the editor's Init put Initial on (the default patch before)
        - A Program Change or Load (NRPN 117/3) to a program not saved puts Bass Lead on for #0, and Initial for #1-7 (nothing
          changed before)
        - Program Change #8 puts Bass Lead on, and #9-15, with nothing yet, Initial (ignored before)
    - **The factory program #8, Bass Lead**: the default patch, which cannot be written; as before, the synth powers up with it
      while no program #0 is saved
    - **Initial**, a neutral patch to start from: the default patch with EG 1 Decay (and its release) at the shortest, the filters
      open with no resonance and no envelope on them, and no chorus or delay
    - Editor: **Browser MIDI Link in "MIDI In"**, to be played by another page of the same Web browser (e.g. PRMC-1 Web),
      with no virtual MIDI port and no permission for MIDI devices
    - Editor: the factory program
        - Recall Factory (Presets panel) puts #8 on, and Program has #8 for Program Change
        - An empty user preset is Bass Lead for #0, and Initial for the others, as a program not saved
    - Editor: the icon "MS t2" ("t2" before), a pair with "MC t9" of PRMC-1 (type-9) Web
    - "patches": "Bass_Lead-spms1_type2.json" and "Initial-spms1_type2.json" in place of "Init-spms1_type2.json", and
      "Factory_Presets-spms1_type2.json", the factory programs as user presets for Load All
    - Patching: Notes: the patches that fold back, and how to soften it
    - The licenses of the other software in the built files
        - The UF2 files: "bin/licenses" (Arduino-Pico, the Raspberry Pi Pico SDK, TinyUSB, etc.)
        - SPMS-1 Web: at the beginning of "spms1_web_synth.js" (Spinel, mruby, Emscripten and musl)
        - READMEs: mruby, whose code is in Spinel's runtime
- v0.15.1 (2026-12-23):
    - The default patch: Noise 1 White on LFO 1 S&H In (nothing before), so that Out S&H puts out random steps as it is routed;
      the sound the same, with Out S&H on nothing
    - Built with Spinel 2026.12.22.1 (2026.12.22 before); the code it makes and the runtime the same
    - Fixes: Editor: LFO 1 and Mixer 1 overlapped in the Patch tab's first layout (LFO 1 is taller since S&H was added)
- v0.15.0 (2026-12-22):
    - Not compatible:
        - A patch saved in the flash (NRPN Save) is not loaded, the numbers of the patch being more (the default patch instead);
          keep it with Get Patch in the editor before updating, and send it again after
        - The sketch builds for I2S by default (PWM Audio before), with no sound from GP28 and GP27; for PWM Audio, uncomment
          `SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S` (`SPMS1_USE_I2S_INSTEAD_OF_PWM_AUDIO` is gone). The UF2 files are for both, as before
    - LFO 1: **S&H In and Out S&H added**, a sample and hold: S&H In held at the start of each cycle and at a reset, put out
      times Level (e.g. Noise 1 White on it for random steps at the rate); nothing on S&H In in the default patch
    - The default patch: Chorus 1 Mix 64 (half and half; 34 before)
    - **The MIDI handled in Ruby on core 0**, by mruby/c ("spms1_control.rb"; in C before), while core 1 runs the synth Spinel
      made; SPMS-1 Web runs the same handlers, compiled by Spinel. The output the same, sample for sample
        - Debug Print: `midi max`, the longest that a MIDI message took on core 0
        - The license of mruby/c in the READMEs, beside Spinel's
    - Built with **Spinel 2026.12.22** (2026.10.25 before); the renders the same, sample for sample
        - The runtime whole, with Spinel's own newlib port, in place of the MCU's exclusions; Float is float by Spinel's own
          switch (`SP_USE_FLOAT32`, matz/spinel#16475, which came of this sketch)
        - Float#to_i raises as Ruby says again (FloatDomainError, RangeError; the MCU left the checks out before)
        - The synth runs as Spinel entries (`--ext-init`, `--ext-entry`): set up once, then a call a buffer from `loop1()`;
          a Ruby raise comes back to the sketch
        - The simulators on Windows built with Spinel's own Windows port; `spinel_mcu/update.sh` and the workflows take a
          commit or a fork of Spinel too
    - Built with Arduino-Pico 6.5.0 (6.4.0 before)
    - The load about 4% more: max 1238 us with I2S on the device, about 93% (1188 us before; `underruns` 0), mostly by Spinel's
      runtime and entries
    - Editor: **a Scope tab**, the waveform and the spectrum of SPMS-1 Web or of an audio input (e.g. the device through an audio
      interface)
        - The waveform over 1 to 8 cycles of the last note or 2 to 50 ms, with a Gain (Auto, or x1 to x32)
        - The spectrum with the frequencies Linear or Log, and the levels in dB, Linear, or Normalized
        - Harmonics: marks where the harmonics of the last note are, and where those over the Nyquist frequency fold back to
        - Freeze, and Beside Controls: the Scope on the right half of the Controls tab too (from 801 px wide)
    - Editor: the soft keyboard and the PC keys
        - The PC keys play with the soft keyboard hidden too, with the octave buttons and Hold in its bar, and the note of the
          A key shown (e.g. "A = C4"); hiding it no longer turns Hold off
        - The PC keys from A = C-1 up to A = C8 (K = C9, the last key), at any width of the window
        - The line between two white keys no longer shows as two thin lines on some displays (e.g. at 125%, 150% and 175% of the
          display scale of Windows)
    - Editor: the tabs stay at the top right while the page is scrolled, and the Controls and Patch tabs come back where they were
      scrolled; the MIDI settings on one line at a window 960 px wide
- v0.14.0 (2026-12-07):
    - Chorus: the 4-point cubic interpolation of the delayed sound (the linear one before)
        - Less of the high frequencies wavering with the delay time sweep (about 1 dB at 12 kHz; 0 to -3 dB before)
        - The load the same, with the delay line in a C array of the host, as the signal bus (max 1188 us with I2S on the device,
          about 89%; 1190 us before)
    - PWM Audio: the 3rd-order noise shaping (the 1st order before)
        - The noise about 3 dB lower below 13 kHz
        - A little more of the load than with I2S (max 1197 us on the device, about 90%; `underruns` 0)
    - Patching:
        - Filter Drive: the saturation of the low pass in the op-amp diagram (across C2), the same at any cutoff up to about 1.9 kHz,
          where its step stops growing
        - Examples: the envelope on the resonance and on the wave (Osc 1 Wave), and a ring modulator (Osc 2 on the amp)
- v0.13.0 (2026-12-02):
    - Filter Drive: a little from about Cutoff 115 up too (e.g. the filters open; none before), a quarter of the saturation of
      the low pass left there; about the same at x1 (the default)
    - Patching: why the two leaks of the filter differ (the band pass as a limiter across the capacitor, the low pass as the OTAs)
- v0.12.0 (2026-12-01):
    - **Filter: an oscillator on the cutoff (an FM of the filter) no longer folds back**: the Pitch, Mod 1 and Mod 2 In, and the
      coefficients by the cutoff, every sample (every 4 samples before): -82 to -69 dB below 5 kHz (-35 to -23 dB before)
    - LFO: Level Mod In and Reset In every sample (every 4 samples before); Rate Mod In as before
        - With the Filter's: about 5% more load (max 1190 us with I2S on the device, about 89%; 1136 us before)
    - Filter Drive: less of the 2nd harmonic, about 6 to 12 dB below the 3rd (as much as the 3rd before); the same at x1 (the default)
    - Add sim_aliasing ("sim_aliasing" folder), which measures the aliasing with sim_render and keeps the latest measurement
    - Patching: the aliasing as measured, and the Filter Drive at a high and a low cutoff
- v0.11.0 (2026-11-30):
    - **Filter: the resonance of a loud input stands out more**: the leak of the band pass integrator
      twice as wide, the soft clip's ceiling 8.0 and its bias 1/4 (4.0 and 1/8 before), the same shape
        - The output level by the resonance from Q 5.7 (value 76): -0.85 dB an octave of Q, and 2 dB more just below the
          self-oscillation (value 112 to 118), so that it is about as loud as before (-6.7 dB at value 118, -2.8 dB before)
        - The self-oscillation: the same pitch, tone, and level (twice as high in the loop), so that an input comes out
          about 6 dB lower against it
        - The default patch sounds the same (within -54 dB)
    - **Filter Drive saturates the low pass**: the low pass integrator leaks too, by the same soft clip,
      at a step in proportion to the cutoff (4 * g, 0.5 at most, faded out at a high cutoff as the self-oscillation), with
      biases that grow with the Drive, so that a higher Drive adds the 3rd harmonic from about value 28, and the 2nd as much
      from about 52 (next to nothing at x1, the default patch); the leak of the band pass holds the resonant peak down as
      before (with half the effect, as it is twice as wide), its bias growing a little with the Drive too
        - The self-oscillation as before (kappa raised to make up for the leak of the low pass)
        - The load estimated: 1248 us to 1270 us a buffer of 1333 us (the default patch with a note held)

- v0.10.0 (2026-11-29):
    - **Dump** (NRPN 117/6): the synth sends its patch back (the NRPN entries, the CC values and the name), by the port
      that it came from, one message a loop
        - Editor: **Get Patch** gets it by MIDI In (Undo goes back); the tooltips of Program Change and Send Patch
          point to it
    - README: who made it and where, first; the features under a heading
    - Release (`spms1_development.md`): the folder's archive and the release on GitHub, with the tag `type-2-vX.Y.Z`
      on the merge commit on main

- v0.9.0 (2026-11-24):
    - Built with **Spinel 2026.10.25** (2026.09.12 before): the runtime taken in with the MCU's patch carried over;
      the renders the same, sample for sample; the load about the same (estimated: 1245 us to 1248 us a buffer of
      1333 us, the default patch with a note held; on the device min 1121 us, max 1124 us with I2S, min 1122 us,
      max 1127 us with PWM Audio, `underruns` 0)
        - On the MCU: Spinel's signal poll at each loop read as a constant 0 (it took the load to 1401 us), the
          slab allocator off, the regexp engine and IO::Buffer left out
        - `spinel_mcu/after_spinel.sh`, run by the build scripts after Spinel: the ffi_func externs under their own
          names (for the static inline bus and Dsp functions), and Spinel's own files named without the full path
        - Windows simulators: the runtime built with -flto
- v0.8.1 (2026-11-24):
    - Editor: **Save** and **Load** (Save JSON and Load JSON before), **Save All** and **Load All** (Export All and
      Import All before), of JSON files
    - The synth the same as v0.8.0 (the load the same)
- v0.8.0 (2026-11-24):
    - **Programs #0-7**: Save keeps the patch as the program that NRPN 117/4 (Program) selects, each in a 4 KB sector of
      the flash of its own, with its name (SysEx command 02, 32 bytes of ASCII); **Program Change #0-7** puts a program
      back, fading the output out and in (about 20 ms of silence); program #0 is loaded at power-on
        - Wait about 30 ms after a Program Change before CCs or NRPN, which the program replaces until it is put back
        - The patch saved before (one) is read as program #0 until #0 is saved; Save and Load act on the program that
          NRPN 117/4 gives before each (#0 without it, as before); there is no program the synth is "on"
        - Debug Print: the name of the patch, and those of the programs #0-7, one a report in turn
        - **Clear** (NRPN 117/5): the program that NRPN 117/4 gives not kept
        - The EEPROM's 4 KB in RAM no longer taken (the programs read where they are in the flash)
    - Editor: Save to Device with the program #0-7 to save as, and the name; Program Change sends it to the synth; the
      name of the patch sent (as SysEx) with the whole patch and whenever it changes; Clear, on the synth and of the
      user presets
    - Editor: **User presets #0-7** in the browser (Presets panel), as PRA32-U2 Editor: Store (to Browser) and Recall (from
      Browser); Save to Device writes the user preset of the same number too, and a Program Change (sent, or at
      MIDI In) shows it as the synth has it, to edit on from there (otherwise Send Patch is marked); Undo Store, Import
      All and Export All of them
    - Editor: **Reset Values** (Initialize Values before) puts the values back to the patch's as it was loaded or saved
      last, or with Shift to those of Init (the default patch)
    - "patches/Init-spms1_type2.json": the default patch, Init, as the editor's Save JSON saves it
    - sim_load: `--program-load` counts putting a program back (about 71 us, once, while silent); the tests of the
      programs in CI (sim_render compared with CRuby, and SPMS-1 Web)
    - The same load as v0.7.3 in the estimate (1245 us a buffer of 1333 us, the default patch with a note held)
- v0.7.3 (2026-11-23):
    - Built with Arduino-Pico 6.4.0 (6.3.0 before); the same load and RAM in the estimate
    - Filter: The output clip in fewer steps, the same curve (the renders the same), a little lighter
      (estimated: 1253 us to 1245 us a buffer of 1333 us, the default patch with a note held)
    - sim_load: "loud.txt" and "loud_nolim.txt" set Mixer 2 Level 1 on CC 42 (on CC 19 before, which it left since v0.7.2)
    - Editor: No dark line between two keys of the soft keyboard (where the edges of the keys fell between the pixels,
      e.g. at 125% and 150% of the display scale)
    - Editor: Lighter with a stream of CCs or NRPN received (e.g. a knob turned): the display, the export and the patch
      kept in the browser brought up to date once a frame, not at each of them
- v0.7.2 (2026-11-20):
    - The default patch: **Osc 1 PW** on CC 47 (114 before) and **LFO 1 Level** on CC 45 (116 before), as Osc 1 Shape
      and LFO Depth of PRA32-U2 v3.22.0 (CC 16 and 17, General 1 and 2, as its General Purpose Controller 1 and 2),
      and **Mixer 2 Level 1** on CC 42 (19 before, which PRA32-U2 v3.22.0 makes General Purpose Controller 4)
        - Not compatible: a MIDI controller set to CC 114, 116 or 19 for them is to be set to CC 47, 45 or 42; a patch
          kept (saved to the device, or exported) keeps its own CCs
        - The load as v0.7.1 (the synth core the same)
    - SPMS-1 Web: "Click (or tap) to start the audio" is shown as soon as SPMS-1 Web is chosen in MIDI Out (e.g. as the
      editor opens with it chosen), before anything is sent to it, whatever the editor sends then
- v0.7.1 (2026-11-16):
    - Filters: **Filter Drive** back to v0.6.1: the leak's ceiling down by the gain, x1 to x32, for a saturated
      resonance, with no input clip (as SPMS-1 type-2 drives a filter harder by its input, Gain 1 and Gain 2 and
      Mixer 2, and soft-clips the input by Amp 1 Distortion). The input clip of v0.7.0, not oversampled, folded
      back in the band below 5 kHz (about -46 dB of a saw at C4 at the top, against about -77 dB without it), most of
      it at Filter 1, the first of the two in series, and more as the input went up
        - Not compatible with v0.7.0: a patch with Filter Drive above x1 sounds as in v0.6.1 again
        - The load and the RAM as v0.6.1 (the synth core the same as v0.6.1)
- v0.7.0 (2026-11-16):
    - Filters: **Filter Drive** shared between the input and the loop, as PRA32-U2's: the input
      soft-clipped (the leak's curve, biased, the even harmonics too), and the leak's ceiling down by
      the square root of the gain, so that the Drive puts in harmonics at any resonance while the
      resonance, and the squelch of an envelope on the cutoff, is kept more (with the default patch, a
      pluck at Resonance CC 100 keeps its peak about 5 dB up at the top, from about 0.6 dB before),
      with a make-up gain (the level within about 1 dB); x1 to x8 (x1 to x32 before), short of a
      square wave: a strong distortion is for Amp 1 Distortion
        - Not compatible: a patch with Filter Drive above x1 sounds otherwise (more harmonics, the
          resonance less held down); x1 (the default patch) is as before
        - About 37 us more a buffer (estimated: 1253 us to 1290 us of 1333 us, 94% to 97%, with the
          default patch)
- v0.6.1 (2026-11-11):
    - Filters: The self-oscillation comes out at 0.3 at most (0.25 before): 0.15 at Resonance CC 119
      (as before), 0.21 at CC 120, 0.25 at CC 121, 0.28 at CC 122 and 0.3 at CC 123, as PRA32-U2 v3.21.0,
      with the outputs lowered less at a high resonance (-4.4 dB at CC 123, from -6.0 dB) and more at
      each step up
    - Filters: The self-oscillation starts from silence at any Resonance of it (at CC 119 too, where it did
      not): the tiny value added to the band pass to start it has a random sign (a 16-bit LFSR), not one
      flipped each time, and is 1e-7 (1e-6 before); about 3 us more in the load estimate
- v0.6.0 (2026-11-07):
    - Filters: **Mode** (CC#39) goes LP, BR (band reject, a notch), HP, BP and back to LP (at values 4,
      34, 64, 94 and 124), changing smoothly all the way: the high pass to the band pass and the band
      pass to the low pass with no notch in between. Not compatible: the high pass, at value 124
      before, is now at 64
    - Filters: Add **Out BR**, the band reject (the low pass and the high pass summed), between Out LP
      and Out HP; the signals from Filter 1 Out HP on are numbered one up (two from Filter 2 Out HP on)
- v0.5.1 (2026-11-06):
    - Delay 1 Mix: **No dip in the middle**: the dry input stays at full up to value 64, while the
      repeats come up to full, and then goes down to none at value 124 (it was a crossfade, about 5
      to 7 dB down at value 64)
    - Default patch: Amp 1 Gain 2 (CC#15) powers up at **half** (value 46) instead of unity (value
      64), about 6 dB down, for room to bring a sound up
        - With the Delay 1 Mix above, about 3.5 dB lower in all (the peaks at about -13 dBFS)
    - SPMS-1 Web: Add **"SPMS-1 Web (Built-in, +6 dB)"** to MIDI Out: 6 dB louder, closer to other
      sounds (the peaks above -2 dBFS rounded off)
    - Editor: While Hold is on, a key pressed again while its note is held turns the note off
- v0.5.0 (2026-11-05):
    - Add **Filter Drive**, of Filter 1 and Filter 2 (CC#31, among the favorites): drives the
      filters harder, x1 to x32, for a saturated resonance, with the level kept. A patch saved by
      v0.4.1 loads the default patch, as the entries have changed: the Drives, the Distortion and
      Limiter Sw now sit in their modules (entries 68, 80, 91 and 93), and the entries after them
      are numbered on
    - Add **Amp 1 Distortion** (CC#95, among the favorites): a soft clip with less aliasing (ADAA)
      and a tone after it, ahead of the limiter, x1 to x32, with the level kept for a sound below
      the knee; x1 at power-up
    - Filters: A high resonance is about as loud as a moderate one, and the self-oscillation is
      quieter (0.25 at most, from 0.5), while it holds against the input as before
    - Default patch: Mixer 2 Level 1 at 0.5 instead of 1.0, so that the self-oscillation holds
      while a note plays, and the level is about 6 dB lower, about as loud as a lead sound of a
      typical synth; and Chorus 1 Mix at value 34 (0.25) instead of 64, a lighter chorus
    - Chorus 1 and Delay 1: Out Wet L and Out Wet R, the tap and the repeats alone, whatever Mix
      is, to mix with the dry signal elsewhere, as a send would (the signals from Delay 1 Out L on
      are numbered two up)
    - Filters: Cutoff three semitones down, a C every 12 values, C5 at value 64; the default patch
      powers up at value 88 (C7)
    - LFO 1 Rate: a C every 12 values, C-2 (4.09 Hz) at value 64; it powers up at 6.49 Hz, a
      slightly slower vibrato
    - Lighter: about 150 us less of a buffer in all, with the Drive and the Distortion (about 83%
      on the device)
- v0.4.1 (2026-10-30):
    - Default patch: Mixer 2 Out Level powers up at 1.0 (value 124) instead of 0.5, and Amp 1 Gain 2
      (CC#15) at unity (value 64) instead of 1.96 times (value 88), so the level is as it was, but the
      filters are driven 6 dB harder, 0.5 at Filter 1 with Osc 1 alone: the leak's saturation at the
      resonance comes in sooner, and Osc 2 or a mixer level brought up to full now reaches Filter 1's
      output clip (its knee at 0.75), so the sound rounds off where it stayed clean before; Mixer 2's
      sum is held to one unit, which two sources at full level just reach. A patch saved by v0.4.0
      keeps its own values

- v0.4.0 (2026-10-29):
    - Filters: Filter 2 runs after Filter 1 by default, Mixer 2 into Filter 1 into Filter 2 into the
      amp, one low pass of the fourth order (24 dB/oct), steeper and darker above the cutoff; the two
      are on the same CCs and power up alike, but for the Resonance: Filter 2's, on CC#71, at Q 4.0,
      and Filter 1's, with no CC, at Q 0.71. Each filter and the amp take two audio inputs, at Gain 1
      and Gain 2 (the filters' with no CC; the amp's Gain 2 on CC#15, its Gain 1 with no CC), wired
      so that the gains alone set the filters in parallel. Mode heads each filter's parameters, and
      the gains follow the resonance
    - Keyboard tracking: each filter's Pitch Amt (CC#9) powers up at 0.0, with a Pitch Pol beside
      it, with no CC, which runs the tracking the other way below value 64
    - Oscillators: the pitch and the pulse width take two modulation inputs each, Pitch Mod 1 In and
      Pitch Mod 2 In, and PW Mod 1 In and PW Mod 2 In, EG 1 on each Mod 1 In and LFO 1 on each Mod 2
      In by default, with a Pitch Mod 1 Sw and Pitch Mod 2 Sw (Osc 1's Mod 1 Sw on CC#118); Pitch is
      gone; Pitch Coarse reaches 60 semitones either way, a semitone a step (Osc 2's on CC#85), and
      Pitch Fine 50 cents either way (Osc 2's on CC#76, 10 cents sharp at power-up); Osc 2's PW and
      PW Mod Amts have no CC; Wave reads Saw to Pulse
    - Pitch 1: Bend Pol, with no CC, runs the bend the other way below value 64; Out 1 Bend Sw is on
      CC#119, so the wheel can bend Osc 2 alone, for a sync sound swept against Osc 1 (README has
      the example)
    - Default patch: Osc 1 alone at full level, Mixer 2 Level 1 at 1.0 (CC#19 = 124) and Level 2 at
      0.0 (CC#20 = 4), so Osc 2 is silent until it is turned up, 10 cents sharp
    - Controllers: Breath (CC#2), as the Mod Wheel, with a wheel beside the mod wheel by the soft
      keyboard; the Mod Wheel and Breath each on the bus in four forms (the value, Rev, Inv and Rev
      Inv); General 1 and 2 on CC#16 and 17, and holding a value of the patch while they have no CC,
      as a parameter does; the editor shows them as a General node and panel of their own
    - NRPN: the patch can go as SysEx too, a value a byte, about a quarter of the bytes of NRPN;
      the editor sends it so where the browser allows it (and always to SPMS-1 Web), and Export has
      the format "MIDI bytes, SysEx (hex)"
    - Every module's smoothing starts at 0.0 at power-on, and the levels and gains come up through
      it; the rates, depths, times and the cutoff start where their controls are
    - PWM Audio: a sample is written in about 90 instructions, from about 130 and two calls to
      lroundf, which ran from the flash and now and then held the writes up long enough for the
      output's DMA to pass the synth, a click each; Debug Print shows `underruns`, the count of those,
      0 now
    - Editor: the favorites are 47 (README lists them); the Controls tab's panels in four columns,
      the modulation first and the effects last, moved by dragging and put back by Reset Layout,
      both undone by Undo; every module's panel shown, its title alone when none of its parameters
      is; a long name wraps onto a second line in four columns; the Patch tab's columns keep an even
      gap; Save JSON names the file after the patch and the synth
    - The module ids, Signal IDs and NRPN entries are renumbered (Filter 2, the oscillators'
      inputs, Breath, Bend Pol, Pitch Pol, Pitch), so a patch saved by v0.3.4 is not loaded, and a
      patch sent as NRPN bytes for it is not taken as it was
    - Documents: the Patching examples say what to do in the editor first, and then the MIDI; "Patch
      Editing (NRPN)" opens with a worked example; README walks through the default patch by the
      block diagram; Development on the runtime, the underruns and the load
    - Load: Debug Print on the device 1253 to 1256 us (about 94%), from 1046 to 1047, with the second
      filter, the oscillators' inputs and the controllers; the estimate 1355 us
- v0.3.4 (2026-10-26):
    - The run order of the modules as a C array of the sketch's, as the signal bus, and the reads
      of the CC values and the NRPN table inline ("spms1_midi_read.h"), with the same output, so
      that the common part takes less: about 7% less a buffer on the device (Debug Print: 1046 to
      1047 us, from 1124 to 1129), as in the estimate (1119 us, from 1207)
    - sim_load: Add `--modules`, the load of each module, also with its share of the common part
    - README: Add Getting Started, the steps from the favorites to the patch; Patching: the wiring
      on the editor's Patch tab beside some of the examples
    - Development: Keep the load estimate of the latest version only, with the table of the modules
- v0.3.3 (2026-10-25):
    - USB MIDI: Read 4 bytes a loop (from 8), still more than UART MIDI brings (about 3.2 bytes)
    - Editor: Init and Load (and their Undo and Redo) send what they change between Mute on and off,
      as Send Patch
    - Editor: Keep the Mute button as wide when on, so that the buttons by it do not move
    - Documents: Development (Runtime, Release, and the load estimates), and notes on the editor,
      the time a patch takes to send, and the patch saved
- v0.3.2 (2026-10-25):
    - Save (NRPN 117/2): save the General controls' CCs as they are again, as v0.3.0 did, since a
      General control may set a parameter, Rev or Inv; only a CC that only the Mod Wheel has is
      saved at 0
    - Editor: Save JSON and Export keep the General controls' CCs as they are again
- v0.3.1 (2026-10-25):
    - Save (NRPN 117/2): save a CC that only the controllers (Mod Wheel, General) have at 0, as
      the Mod Wheel's was; a CC that a parameter has too is saved as it is
    - Editor: Save JSON and Export keep such a CC at what it powers up at
- v0.3.0 (2026-10-25):
    - NRPN: Add the system entries (MSB 117), which are not a part of the patch
        - Mute (117/0): fades the output out over 4 ms and holds it silent, and fades it back in;
          a Mute on is never missed, however soon Mute off follows it
        - Reset (117/1): puts the default patch back
        - Save (117/2): keeps the patch in the flash, taken only while Mute is on
        - Load (117/3): puts the patch saved back, taken only while Mute is on
    - Load the patch saved at power-on, if it was saved by a version with the same numbering
      (module ids, Signal IDs and NRPN entries); the Mod Wheel's CC is saved at 0
    - All Sound Off (CC#120): as All Notes Off; the envelopes release
    - Editor: Send Patch between Mute on and off, a Mute button, and Save to Device
    - Editor: Export: add "Mute while loading" (on by default)
    - Editor: Save JSON and Export keep the Mod Wheel's CC at what it powers up at
- v0.2.2 (2026-10-24):
    - Fix the NRPN MSBs of the routing example of sim_render
- v0.2.1 (2026-10-24):
    - Editor: Keep the soft keyboard at the bottom of the window on both tabs, and with Wide too
    - Editor: Keep the page from widening on the Patch tab, where a scrollbar comes and goes
- v0.2.0 (2026-10-24):
    - NRPN: Move the categories to MSB 112-116 (from 0-4), clear of the NRPNs of GS and XG;
      a patch sent as NRPN bytes for v0.1.x is not taken
    - Change the default patch: EG 1 Sustain 1.0 (CC#30 = 124), and Amp 1 Gain 0.7 (CC#15 = 88),
      under the limiter
    - Editor: Light up a held key of the soft keyboard whole
- v0.1.3 (2026-10-24):
    - Editor: Keep the soft keyboard at the bottom of the window on the Controls tab at any height,
      with 100px keys in a window up to 640px high
- v0.1.2 (2026-10-24):
    - Change the default patch: EG 1 Decay 88 (from 94), a pluck that dies away in about 1.3 s
    - Editor: Show two octaves of keys on a touch screen other than a phone, and an octave on a phone
    - Editor: Move a panel of the Controls tab by arrows in one column, as on a phone
- v0.1.1 (2026-10-24):
    - Editor: For iPhone: keep the page from scrolling under the soft keyboard, and keep the soft
      keyboard at the bottom of a window from 480px high
- v0.1.0 (2026-10-24):
    - First release
