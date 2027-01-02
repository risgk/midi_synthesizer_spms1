MIDI Synthesizer SPMS-1 (type-2) v0.18.0
========================================

- MIDI Synthesizer made with Spinel (Ruby AOT Compiler)
- Developed by ISGK Instruments (Ryo Ishigaki)
- <https://github.com/risgk/midi_synthesizer_spms1/tree/main/spms1_type2>
- [日本語版 README](./README.ja.md)
- [Changelog](./CHANGELOG.md)


Features
--------

- Monophonic MIDI-controlled semi-modular Synthesizer for Raspberry Pi Pico 2
- Controlled by MIDI as a sound module
- Last-note priority with one note of memory: releasing the newest note while the one before it is still held goes back to that one, legato (for trills)
- 48 kHz audio output: 24 bit through an I2S DAC, or PWM Audio (no DAC needed)
- Oscillator: a sawtooth-to-pulse morph with pulse width (CC#47), and pulse width modulation (PWM) on two inputs of its own, beside the pitch's two, the envelope and the LFO by default on each pair, on CC#8 and 103; and the sawtooth and the pulse on outputs of their own too, and on Osc 1 a sine sub an octave down
- Hard sync: Osc 2 restarts where Sync In, Osc 1's sawtooth by default, rises through zero, at the point between two samples it crosses, with the step rounded off by PolyBLEP as a wrap's is (Sync Sw, CC#112)
- Envelopes: two ADS envelopes, EG 2 on the amp's Mod 2 In, an organ's at power-up, on CC#52, 53 and 54, with the release switch of both on CC#105
- LFO: triangle (PolyBLAMP) and square (PolyBLEP), each on an output of its own, and a main output crossfading from one to the other (Wave, CC#33); the unipolar square on Out Square Unipolar and its Inv; a reset input, on Note Gate by default, that restarts it at each note with Reset Sw (CC#113) on; a sample and hold (S&H In, on Noise 1 White by default, held at each cycle and reset, on Out S&H)
- Filters: two ZDF/TPT State Variable Filters (with a nonlinear leak on the band pass integrator, solved by the one-step Newton method), each with low pass, band reject, high pass and band pass outputs and a main output mixing them, LP to BR to HP to BP to LP (Mode, CC#39), and two audio inputs, each with a gain; in series on the same CCs by default, a low pass of the fourth order (24 dB/oct), the first with a resonance of its own, with no CC
- Amp: two audio inputs, each with a gain of up to +12 dB (CC#15), with a look-ahead limiter that holds the peaks under the one-unit clamp, rounded off rather than cut (Limiter Sw, no CC, on at power-up), and ahead of it a distortion, x1 to x32 into a soft clip with ADAA, not symmetric, and a tone that follows the drive, on CC#95
- Chorus: mono in, stereo out, as a module in the run order
- Delay: stereo, with feedback, as a module in the run order (up to 340 ms)
- Pitch: the note's pitch as a module in the run order, with portamento as an exponential lag (CC#5), pitch bend past it (range on CC#57) and a stretch of the keys (CC#22)
- Stereo output: the chorus spreads the mono voice into a left and a right, and the delay keeps them apart
- Scripts in Ruby: a script plays the synth, or takes the MIDI on its way to it, in the browser and on the device, with knobs, buttons and LEDs on the pins (see [Scripting](./spms1_scripting.md))


Required Hardware
-----------------

- Raspberry Pi Pico 2 (RP2350)
    - [Raspberry Pi Pico 2](https://www.raspberrypi.com/products/raspberry-pi-pico-2/)
    - I2S DAC hardware (48 kHz/24 bit, the default of the sketch)
        - Pimoroni [Pico Audio Pack](https://shop.pimoroni.com/products/pico-audio-pack) (PIM544)
        - [Adafruit PCM5102 I2S DAC](https://www.adafruit.com/product/6250) (Product ID: 6250)
        - GY-PCM5102 (PCM5102A I2S DAC Module)
    - Or PWM Audio output, without a DAC: uncomment `SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S` in "spms1_synth.h"
        - Or a script sent to the device chooses it, and the pins (see [Scripting](./spms1_scripting.md))
        - L on GP28 and R on GP27, as on the Pimoroni [Pico VGA Demo Base](https://shop.pimoroni.com/products/pimoroni-pico-vga-demo-base) (PIM553)
        - Connect the pins to a line input of an amplifier or an active speaker. Do not connect headphones or a
          passive speaker to the pins: a large current may flow and damage the Pico or the devices
            - The audio jack of the Pico VGA Demo Base comes after the circuit of "PWM audio" in
              [Hardware design with RP2040](https://datasheets.raspberrypi.com/rp2040/hardware-design-with-rp2040.pdf)
              (a buffer, an analogue filter and AC coupling), which can be connected to an amplifier or headphones
        - An RC low pass filter on each output is recommended, to take out the PWM ripple
            - It also reduces the radio noise (EMI) radiated from the cables carrying the square waves:
              put it close to the pins, not after the cable
        - Without the RC filter, reduce the level with resistors or the input gain (volume) of the connected device:
          the PWM ripple (3.3 V square waves) may saturate the input (e.g. of an audio interface) and cause beeps or noises,
          even when its level meter looks fine
        - The PWM level (3125 steps) is quantized with 3rd-order noise shaping (1st-order before v0.14.0) and TPDF dither
        - Each sample is split into 5 PWM periods (PWM carrier: 240 kHz instead of 48 kHz), so the carrier is easier to filter out
          and less likely to cause beeps or whines in active speakers (`SPMS1_PWM_AUDIO_SUBPERIODS`: 1 or 5)
    - System clock (sysclk) of the RP2350
        - The standard 150 MHz, not overclocked. Leave "CPU Speed" in the "Tools" menu of the Arduino IDE at 150 MHz
        - One sample takes exactly 3125 clock cycles, so the sampling rate is exactly 48 kHz of the Pico's clock
        - I2S
            - Only the bit clock (BCLK) is slightly uneven, by up to 7 ns, but in the same pattern every sample. What this could
              add to the sound is around multiples of 48 kHz, too high to hear
            - The DACs above make their own internal clock from BCLK, which should even it out further
            - For an even BCLK, set `SPMS1_KEEP_SYSTEM_CLOCK` to 0 in "spms1_synth.h": overclocked 153.6 MHz


Required Software for Modification
----------------------------------

- [Arduino IDE](https://www.arduino.cc/en/software)
    - The sketch is the "spms1" folder: open "spms1/spms1.ino". The editor, the READMEs and the
      tools stay in this folder, outside it
- Arduino-Pico = Raspberry Pi Pico/RP2040/RP2350 (by Earle F. Philhower, III) core
    - Additional Board Manager URL: <https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json>
    - This sketch is tested with version 6.5.0: <https://github.com/earlephilhower/arduino-pico/releases/tag/6.5.0>
    - Info: <https://github.com/earlephilhower/arduino-pico>
    - Board: "Raspberry Pi Pico 2", with USB Stack: "Adafruit TinyUSB" in the "Tools" menu
    - Flash Size: "4MB (no FS)", the default: the programs saved are kept below the file system, and a build with one
      would not find them
- Or, without Arduino: [Raspberry Pi Pico SDK](https://github.com/raspberrypi/pico-sdk), CMake, and GCC 15 (arm-none-eabi)
    - The same synth, with the same USB MIDI, UART MIDI and programs, and the same Debug Print on the USB serial
    - This is tested, on the device with I2S, with version 2.3.1 of the Pico SDK (with its submodule "lib/tinyusb"): <https://github.com/raspberrypi/pico-sdk/tree/2.3.1>
    - Run these in "spms1_type2", with the folders of the Pico SDK and of the toolchain; then copy
      "build/pico_sdk/spms1_pico_sdk.uf2" to the Pico 2

      ```
      cmake -S pico_sdk -B build/pico_sdk -DPICO_SDK_PATH=... -DPICO_TOOLCHAIN_PATH=...
      cmake --build build/pico_sdk -j
      ```

    - Options, for the first command: `-DSPMS1_PWM_AUDIO=ON` for PWM Audio, `-DSPMS1_NO_SAVE=ON` for no Save, and
      `-DSPMS1_TEST_PHRASE=ON` to have a phrase played, for a test with no MIDI device
    - The pins are at the top of "pico_sdk/main.c"
- Spinel
    - Release: 2026.12.22.1 <https://github.com/matz/spinel/tree/2026.12.22.1>
    - The Spinel output file "spms1_main.c" needs no editing. Spinel writes it with
      `--ext-init Spms1_main --ext-entry Spms1.process_buffer`: `Spms1_main()` sets the synth up, and
      `sp_Spms1_s_process_buffer()` makes a buffer and returns, which the sketch's `loop1()` calls
      through `Spms1_main_try`, as the contract of Spinel's header says, so that a Ruby raise comes
      back as its class name and message ("spms1/spms1_run.h", shared with the hosts but SPMS-1 Web).
      "spinel_rt_mcu_cold.h" in this sketch, included at the end of "spinel_rt.h", declares
      `sp_Spms1_s_process_buffer` with `__attribute__((section(".time_critical"), flatten))`, which puts
      the synth core in RAM
    - What the core calls while it plays, the MIDI accessors in "spms1_midi_state.h" and the audio
      output in "spms1_synth.cpp", is put in RAM as well, with `SPMS1_RAM_FUNC`. From flash it would be
      fetched through the XIP cache, which core 0's USB code shares, and a burst of MIDI
      would slow the synth's buffer by evicting it
    - The signal bus is a C array of the sketch's, in "spms1_bus.h", which "spinel_rt_mcu_cold.h"
      includes at the end of "spinel_rt.h", so that a bus read or write inlines as one load or store
      rather than going through a checked Spinel Array; so is the run order of the modules, which the
      per-sample dispatch reads for every module, and the reads of the CC values and the NRPN table
      that the synth makes for every parameter once a buffer inline from "spms1_midi_read.h"
    - The clamps are the larger and the smaller of two Floats, from "spms1_dsp.h", included the same
      way, each one instruction (`vmaxnm.f32` or `vminnm.f32`) where Ruby would compare and select;
      so is the delay line of the chorus (since v0.14.0), a C array as the signal bus, so that the four
      samples a tap its cubic interpolation reads are four loads (the interpolation itself is in Ruby)
    - "spms1_main.c" is generated in "spms1" with
      `spinel spms1_main.rb -c --rbs sig --ext-init Spms1_main --ext-entry Spms1.process_buffer`, then changed by
      `sh spinel_mcu/after_spinel.sh spms1/spms1_main.c` (run from "spms1_type2"; "sim_render/build.sh"
      does both), which says why. The type seeds
      in "spms1/sig" keep the filter states, the parameter smoothing and the bus writes unboxed;
      "spms1/sig/spms1_filter.rbs", "spms1/sig/spms1_dsp.rbs" and "spms1/sig/spms1_framework.rbs" say
      why they are needed
- mruby/c (vendored in "spms1/src/mrubyc"; nothing to install)
    - Commit: 1060f51 <https://github.com/mrubyc/mrubyc/tree/1060f51>
    - The VM of the scripts in Ruby (see [Scripts in Ruby](./spms1_development.md#scripts-in-ruby)), and one of those that can run the phrase in Ruby,
      "spms1_phrase.rb"; by default the phrase is the one in C, with no VM, and is not in the sketch. To change the one in Ruby, mrbc from mruby is needed too (see [Phrase in C or Ruby](./spms1_development.md#phrase-in-c-or-ruby))
- mruby (vendored in "spms1/src/mruby"; nothing to install)
    - Release: 4.1.1 <https://github.com/mruby/mruby/tree/4.1.1>
    - The other VM for the scripts, with more of Ruby, chosen in a build (see [Scripts in Ruby](./spms1_development.md#scripts-in-ruby)); it can run the phrase too
- Ruby (CRuby), to change the patch's numbers or the default patch, or to add a module: they are
  kept in "spms1_patch.yaml", and `ruby patch_gen/spms1_patch_gen.rb` writes them out to
  "spms1/spms1_patch.rb" (read by "spms1/spms1_main.rb"), the default patch of "spms1/spms1_default_patch.h"
  (for Reset, read by "spms1/spms1_midi_state.h"), "spms1/spms1_parameters.h" (the declaration that
  keeps the parameters' per-buffer function out of the per-sample loop's), the tables of "spms1_editor.html", the NRPN
  tables of "spms1_patching.md" and "spms1_patching.ja.md", and the wiring of the loop in
  "spms1/spms1_main.rb" (see [Adding a Module](./spms1_development.md#adding-a-module)). Run it, then regenerate "spms1/spms1_main.c"; `--check` only
  says whether the files are up to date


Usage
-----

### Prebuilt Binary

- "spms1_i2s.ino.uf2" (in the "bin" folder) is for Raspberry Pi Pico 2 and Pimoroni Pico Audio Pack,
  Adafruit PCM5102 I2S DAC, or GY-PCM5102
- "spms1_pwm_audio.ino.uf2" (in the "bin" folder) is for Raspberry Pi Pico 2 with PWM Audio output, built with L on GP28 and R on GP27


### Getting Started

A path from the sound the synth powers up with to a patch of your own, a step at a time, with the
[Block Diagram](#block-diagram) of the default patch at hand: its modules are the panels of the
editor's Controls tab and the nodes of its Patch tab. Open "spms1_editor.html" (see
[Web Editor](#web-editor)) and choose the synth, or SPMS-1 Web (Built-in), in "MIDI Out".

1. Favorites: the Controls tab opens with "Show favorites only" ticked, showing the 22 parameters
   the default patch marks as favorites:
   Pitch 1 Glide and Bend Amt; EG 1 Attack, Decay and Sustain; LFO 1 Wave, Rate and Level; Osc 1 Wave, PW, Pitch Mod 2 Amt and PW Mod 2 Amt (by LFO 1);
   Filter 2 Cutoff, Resonance, Pitch Amt, Mod 1 Amt (by EG 1) and Mod 2 Amt (by LFO 1);
   Amp 1 Gain 2 and Distortion; Chorus 1 Mix; and Delay 1 Mix and Time.
   Recall Factory #9, Fat Bass Lead, has 49 of them, for more to turn, with Osc 2 and the sub oscillator mixed in.
   #10, HP-LP Lead, and #11, Fat HP-LP Lead, are the two with Filter 1 a high pass: raise Filter 1 Cutoff (CC#48) to thin the sound out.
   Mark more with the star as you find them. Osc 2's Pitch Mod Amts are on Osc 1's CCs, and each
   parameter of Filter 1 on Filter 2's but its Resonance, which has no CC, so a slider of one moves
   the other's with it, whether or not that one is shown
2. Parameters with a CC: clear "Show favorites only" to show every parameter with a CC. What each
   does in the default patch, and what it powers up at, is told below the Block Diagram; the knobs
   of a MIDI controller reach them too
3. Parameters with no CC: tick "Show parameters with no CC" to show the rest, in blue, such as
   Mixer 1's levels and Pitch 1's Out 2 Bend Sw; a slider of one sets the value its slot holds, sent
   as NRPN
4. Patch changes: the Patch tab shows the patch as a diagram of its own, every input and parameter
   included; drag a wire from an output to an input or a parameter to change what feeds it. The
   [Examples](./spms1_patching.md#examples) of Patching give ideas, each with what to wire

Undo takes a change back, Reset Values puts the values back and keeps the wiring, and Init
puts Initial on, a neutral patch to start from; Recall Factory #8, Bass Lead, is the sound at power-up, #9, Fat Bass Lead, a thicker one, and #10 and #11 the two with a high pass and a low pass in series. Keep a patch with Save (a JSON file), or in the synth with Save to Device, as one of
its programs #0-7, which Program Change #0-7 puts back.


### Web Editor

- Cross-platform web-based parameter controller via Web MIDI API: "spms1_editor.html"
    - While the page has scrolled the header away, the tabs show at the top right of the window too. The Controls and Patch
      tabs come back where they were scrolled
    - If Web MIDI is not available or not allowed, a note under the MIDI settings says so; SPMS-1 Web (Built-in)
      can still be played
    - Its Controls tab shows a slider for each parameter, those with no CC in blue; these are
      hidden until a CC is given to one or it is marked as a favorite, unless "Show parameters with
      no CC", cleared by default, is ticked, and the choice is remembered. The slider of one with no
      CC sets the value its slot holds, sent as NRPN. A module with none of its parameters shown
      keeps its panel, its title alone
    - "Show favorites only", ticked by default, shows the parameters marked as favorites (the star)
      alone, with or without a CC, and the choice is remembered
    - A panel there is moved by dragging its heading, within its column or to another, with the
      columns two or four to a row, and in one column (as on a phone) by the arrows at the right of
      its heading, changing places with the panel next to it in the order of the columns one after
      another. Where the panels are is kept in the browser, the same for every patch, and Reset Layout puts them back:
      the modulation, General and Pitch 1 to LFO 1 and then Mixer 1, in the first column, the sources, Osc 1 to
      Mixer 2, in the second, Filter 1 and Filter 2 in the third, and Amp 1 to Delay 1 in the last. Moving a panel and Reset Layout are undone by Undo, as a change to the patch is
    - A note in parentheses follows a parameter's name there: its range, as "(White to Red)" on
      Noise 1 Color, or, on a level or a modulation amount, what the patch routes to the input it
      scales, as "(Osc 1 Sub)" on Mixer 2 Level 3, kept up to date as the routing changes. On the
      Patch tab it is in the name's tooltip
    - What a value comes to in the synth, as "2.09 kHz, C7" on Filter 1 Cutoff or "Q 4.00" on Filter 1 Resonance, is in the
      tooltip of the value on both tabs, and shown over the thumb of a slider while it is moved. "at +1.0" on a modulation
      amount is what an input of +1.0 is worth, with its Pol and its Sw
    - A click on the faint star left of a parameter's name marks it as a favorite, and the star turns
      the color of its module and its row a light tint of it; on the Patch tab its row is tinted too. The favorites are saved
      in the patch (JSON) and undone like any other change. Where SysEx is allowed they go to the synth as the name does, which makes no sound of them but
      keeps them with the patch by Save, for Get Patch to put them back. Load, Recall, Recall Factory and Init
      put on those of the patch, and the places of its nodes; a patch or a Reset arriving at MIDI In, but by Get Patch, leaves them
    - On its Patch tab a value is dragged up or down like a knob, with Shift for fine steps, or
      stepped by the wheel while it is being edited
    - On the Patch tab, far nodes are wired without zooming out: a wire dragged near an edge of the
      canvas moves the view that way; an output clicked is held, while the view is panned, zoomed or
      pinched, until an input is clicked (Esc or a click on the background lets go); and a click on
      an input or a parameter, on its port or on what it reads, lists the outputs to pick its source
      from, node by node, narrowed by what is typed
    - Every value it sets or shows runs from 4 to 124, the range the synth uses; one outside it,
      from MIDI In or a patch file, is drawn in to the nearer end, which reads the same
    - Its Reset Values sets each CC value and each parameter's value with no CC back to what the patch had as it was
      loaded or saved last (Load, Recall, a Program Change followed, Store, Save to Device, Init), or with Shift to
      those of Initial, and sends them, as every change is sent; the wiring is kept
    - Its Scope tab shows the waveform and the spectrum of SPMS-1 Web, or of an audio input (e.g. the device through
      an audio interface): the waveform over 1 to 8 cycles of the last note or 2 to 50 ms, with a Gain (Auto, or x1
      to x32); the spectrum with the frequencies Linear or Log and the levels in dB, Linear or Normalized (the
      highest at 1), with marks of the harmonics of the last note above it and of where those above the Nyquist
      frequency fold back to under it; Freeze stops it. With Beside Controls, the Scope shows on the right half of the
      Controls tab too, with the same settings (from 801 px wide). The settings are remembered
- Built-in software keyboard for note input and testing
    - Beside the keys, a pitch bend wheel, from -8192 to +8191, springs back to the center when let go,
      a mod wheel moves the CC that Mod Wheel is on in the patch, and a breath wheel the CC that Breath is on
    - Click its heading to hide it, so the patch editor or the controls take its height; the editor remembers
      which, and the keys of the PC keyboard still play while it is hidden (Z and X shift their octave), with the octave
      buttons, Hold and Panic left in its bar; Hold stays on as it is hidden
    - Panic sends All Sound Off and centers Pitch Bend. The editor follows the Channel Mode messages
      arriving at MIDI In as the synth takes them (below), and CC#120 to 127 cannot be given to a
      parameter
- Graphical patch editor on its Patch tab
    - Wires module outputs to inputs and parameters, and sets the run order and CC assignments
    - Shows every parameter of every module, those with no CC in blue, so a wire always ends on what
      it feeds
    - Shows the keyboard's signals, the Mod Wheel and Breath on a Controller node, and General 1 and 2,
      whose values are a part of the patch, on a General node of their own (a General panel on the
      Controls tab), though the synth has no such module
    - Saves and loads patches as JSON ("patches/Bass_Lead-spms1_type2.json" is Bass Lead, the default patch, and "patches/Initial-spms1_type2.json" Initial, as the editor's Save saves them; "patches/Factory_Presets-spms1_type2.json" has the factory programs from #8 as the user presets from #0, for Load All, which replaces all of these)
    - Keeps 8 patches in the browser, the user presets #0-7 (Presets panel): Store (to Browser)
      keeps the patch shown with a name (up to 32 ASCII characters, which the patch takes), and Recall (from
      Browser) puts one back (an empty one as the factory program 8 above it, so #0 to #3 as #8 to #11, or as Initial while there is none); Clear empties one; Undo Store brings back the one the last Store,
      Clear (or Save to Device) replaced, in the browser only (again to redo it); Save All and Load All save them to a JSON file and put them back.
      Recall Factory puts back a factory program, which the synth has too: #8, Bass Lead, the default patch, #9, Fat Bass Lead, #10, HP-LP Lead, or #11, Fat HP-LP Lead
    - A patch saved as JSON or copied keeps a CC that only the Mod Wheel or Breath has at what it
      powers up at, 0.0, as Save to Device does: they are played rather than set; Send Patch sends
      where they are
    - Copies the patch as MIDI bytes (NRPN or SysEx) or as an NRPN list, or sends it through Web MIDI
    - Sends the whole patch (Send Patch, or a device newly chosen), and what Init and Load change (also by Undo and Redo), between Mute on and off (NRPN
      Mute), so that the patch is not heard half sent, and so does the patch it copies with "Mute
      while loading" (on by default); every other change goes out as it is. The whole patch goes as SysEx
      where the browser allows it (and always to SPMS-1 Web), and as NRPN otherwise: the default patch is
      about 600 bytes as SysEx, about 0.2 s at 31250 bps (UART MIDI), and about 2,400 bytes as NRPN,
      about 0.8 s at 31250 bps and about 0.5 s by USB MIDI
    - Its Mute button mutes the synth (NRPN Mute), to change the patch unheard, and shows a Mute
      arriving at MIDI In; a Reset (NRPN) arriving at MIDI In puts Initial on the patch shown too
    - Its Save to Device keeps the patch in the synth's flash as the program selected, #0-7 (NRPN Program and Save), with
      its name (32 characters, as SysEx), and in the browser as the user preset of the same number; the synth loads #0
      at power-on (#8 if it is not saved). Program Change sends Program Change #0-11, which puts the program on the synth (if
      it is not saved, the factory program 8 above it, so #8 to #11 for #0 to #3, or Initial while there is none), and so does one arriving at MIDI In: a factory program, or the user preset of the number, if Save to Device wrote it (and Store has not written it
      since, and with an editor of the same version or one numbered alike), is shown as the synth has it, with nothing sent, so that the patch is edited from there; otherwise the
      patch shown stays as it is, the changes made after it go to that program, and Send Patch, marked with a dashed line
      until it is pressed, puts the patch shown on the synth; Get Patch gets the synth's instead, also where the patch shown
      may not be the synth's (e.g. saved there from another editor). With SPMS-1 Web, only the programs saved to it since the
      page was opened are followed. Clear (next to it) makes the program selected not kept in the synth (NRPN Clear)
    - It sends the name of the patch (as SysEx) with the whole patch and whenever it changes, so that the synth's,
      which its Debug Print shows, is the one shown; not after a Program Change it does not follow, until Send Patch
    - Get Patch gets the patch that the synth has (e.g. the one saved, which the synth loads at power-on, or after a
      Program Change) by MIDI In (NRPN Dump, and the name, the favorites and the places of the nodes by SysEx); Undo goes back, and sends it.
      Otherwise the synth takes the editor's when a device is chosen in "MIDI Out", or by Send Patch, in place of its own
    - The side panels (Patch, Run Order, Export) fold to their headings with a click, each remembered;
      with all three folded, the canvas takes the width they leave
    - Its Script tab runs a script in Ruby that plays the synth, in the browser or sent to the device ("Send to Device"), from the
      examples or of your own; see [Scripting](./spms1_scripting.md)
- SPMS-1 (type-2) Web (SPMS-1 Web for short): the synth itself, built into the editor ("spms1_web_synth.js")
    - Select "SPMS-1 Web (Built-in)" in "MIDI Out", and play the soft keyboard (or a MIDI keyboard in "MIDI In")
    - "Browser MIDI Link" in "MIDI In" takes the MIDI messages from another page of the same Web browser which supports it (e.g.
      [PRMC-1](https://github.com/risgk/midi_controller_prmc1) Web), with no virtual MIDI port and no Web MIDI.
      Both pages must be on the same site, or both must be local files
        - The timing depends on the Web browser: for a steadier tempo and sound, use the devices with MIDI
    - "SPMS-1 Web (Built-in, +6 dB)": 6 dB louder, closer to other sounds (the peaks above -2 dBFS rounded off)
        - Without "+6 dB", it sounds as the device does (e.g. to compare with it)
        - With Amp 1 Gain 2 (or Amp 1 Distortion) turned well up, the peaks rounded off can be heard as distortion
    - "spms1_main.c" runs in the Web browser as WebAssembly, so it sounds the same as the device
    - See [web/README.md](./web/README.md)


### MIDI Settings

- MIDI Channel: Channel 1
- Channel Mode messages: All Sound Off (CC#120), All Notes Off (CC#123), and Omni Off, Omni On, Mono On
  and Poly On (CC#124 to 127), end every note as letting it go would, so the envelopes release;
  Reset All Controllers (CC#121) centers Pitch Bend, sets the Modulation Wheel (CC#1) to 0 and
  leaves no NRPN selected, and leaves the other CCs, the parameters', as they are. CC#120 to 127
  are not controls and are not stored as CC values
- USB MIDI Input
    - Manufacturer Descriptor: "ISGK Instruments"
    - Device Name: "SPMS-1 (type-2)"
- UART MIDI Input
    - Speed: 31250 bps
    - GP4 and GP5 pins are used by TX and RX, through `SerialPIO`
    - Any pins can be used, TX and RX swapped included, by changing `SPMS1_UART_MIDI_TX_PIN` and
      `SPMS1_UART_MIDI_RX_PIN`
    - DIN/TRS MIDI is available by using (and modifying) Adafruit MIDI FeatherWing Kit, for example
        - Adafruit [MIDI FeatherWing Kit](https://www.adafruit.com/product/4740) (Product ID: 4740)
        - M5Stack [Midi Unit with DIN Connector (SAM2695)](https://shop.m5stack.com/products/midi-unit-with-din-connector-sam2695) (SKU: U187) in Separate mode
        - Kinoshita Laboratory [MIDI-UART interface-san Kit](https://www.tindie.com/products/kinoshitalab/midi-uart-interface-san-kit/)
        - 木下研究所 [MIDI-UARTインターフェースさん キット](https://www.switch-science.com/products/8117) (Shipping to Japan only)
        - necobit電子 [MIDI Unit for GROVE](https://necobit.com/denshi/grove-midi-unit/) (Shipping to Japan only)
        - necobit電子 [MIDI Unit Mini for GROVE](https://necobit.com/denshi/midi-unit-mini-for-grove/) (Shipping to Japan only)


### Latency

About 4 ms from a MIDI message to the sound that answers it:

- Two output buffers of 64 samples each: 2.7 ms
- MIDI is read once per buffer, so a message waits up to one more: 1.3 ms

That is the synth's own; what the MIDI link and the DAC add sits on top of it.


### [MIDI Implementation Chart](./spms1_midi_chart.md)


### Block Diagram

The default patch. Solid arrows carry audio, dashed arrows carry control.

```mermaid
flowchart LR
  KBD([Keyboard])
  PITCH[Pitch 1]
  LFO[LFO 1]
  EG[EG 1]
  EG2[EG 2]
  OSC[Osc 1]
  OSC2[Osc 2]
  NOISE[Noise 1]
  MIX2[Mixer 2]
  FILTER[Filter 1]
  FILTER2[Filter 2]
  AMP[Amp 1]
  CHORUS[Chorus 1]
  DELAY[Delay 1]
  OUT([Audio Out])

  OSC -->|In 1| MIX2
  OSC2 -->|In 2| MIX2
  OSC -->|In 3, Sub| MIX2
  NOISE -->|In 4| MIX2
  MIX2 -->|In 1| FILTER
  MIX2 -->|In 1, Gain 0| FILTER2
  FILTER -->|In 2| FILTER2
  FILTER -->|In 1, Gain 0| AMP
  FILTER2 -->|In 2| AMP
  AMP --> CHORUS
  CHORUS -->|L| DELAY
  CHORUS -->|R| DELAY
  DELAY -->|L| OUT
  DELAY -->|R| OUT

  KBD -. Note Gate .-> EG
  KBD -. Note Gate .-> EG2
  KBD -. Note Pitch .-> PITCH
  KBD -. Note Gate .-> PITCH
  KBD -. Pitch Bend .-> PITCH
  PITCH -. Out 1 .-> OSC
  EG -. Pitch Mod 1, PW Mod 1 .-> OSC
  LFO -. Pitch Mod 2, PW Mod 2 .-> OSC
  PITCH -. Out 2 .-> OSC2
  EG -. Pitch Mod 1, PW Mod 1 .-> OSC2
  LFO -. Pitch Mod 2, PW Mod 2 .-> OSC2
  EG -. Mod 1 .-> FILTER
  LFO -. Mod 2 .-> FILTER
  PITCH -. Out 1 .-> FILTER
  EG -. Mod 1 .-> FILTER2
  LFO -. Mod 2 .-> FILTER2
  PITCH -. Out 1 .-> FILTER2
  EG -. Mod 1 .-> AMP
  EG2 -. Mod 2 .-> AMP
  OSC -. Sync .-> OSC2
  KBD -. Note Gate .-> LFO
  KBD -. Mod Wheel .-> LFO
```

Osc 2's sync and LFO 1's reset are routed, from Osc 1's sawtooth and Note Gate, but their switches
power up off, so neither takes effect until it is turned on. The mod wheel reaches LFO 1's Level Mod In.
The two filters run in series by default, Mixer 2 into Filter 1 into Filter 2 into the amp, as one
low pass of the fourth order (24 dB/oct), on the same CCs: Filter 2 takes Filter 1 on its Audio In 2
and Mixer 2 on its Audio In 1 at a gain of 0.0, and the amp Filter 1 on its Audio In 1 at a gain of
0.0 and Filter 2 on its Audio In 2, so those gains alone turn the two side by side, with no
rewiring. Filter 1's Audio In 2 is unrouted. Each oscillator's pitch and pulse width have two
modulation inputs each, wired alike: EG 1 on each Mod 1 In and LFO 1 on each Mod 2 In.

Each module is processed once per sample, in the [run order](./spms1_patching.md#the-run-order). Their parameters -- waveform,
cutoff, gain and the rest -- arrive from CC and are left out of the diagram. Parameter names
shorten Amount to Amt, Switch to Sw and Polarity to Pol.

The note's pitch reaches the oscillator through Pitch 1, which glides from one note to the next:
portamento. Pitch 1 Glide is on CC#5, Portamento Time in the MIDI spec, and powers up at 0.0, where
the portamento is off and passes the pitch through exactly as it arrives. Pitch 1 has two
outputs from the one glide: Out 1 feeds Osc 1 and the filters' keyboard tracking, and Out 2 feeds
Osc 2. Out 1 Glide Sw and Out 2 Glide Sw, both on CC#34, turn the portamento on and off
for each output without moving Glide: on from value 64, as a MIDI switch is, and on at power-up,
at value 124. The glide moves only while Pitch 1 Gate In, Note Gate by default, is on: between
notes it holds where it is, so a note played after a rest goes on from there. Pitch Bend comes in on Pitch 1 Bend In, which is added to the outputs past the
glide, so the bend acts at once and reaches the oscillators and the filters' keyboard tracking
alike. Out 1 Bend Sw, on CC#119, and Out 2 Bend Sw, with no CC, power up on; one set off, Out 1's
below 64 on its CC and Out 2's in category 4, leaves its output unbent, so the bend can move Osc 2
alone, which sweeps a sync sound against Osc 1 from the wheel. Pitch 1 Bend Amt is the
bend range, half a semitone a step: on CC#57, 2 semitones either way at value 8, an octave at
value 28, where it powers up, and 5 octaves at value 124; Bend Pol, with no CC, powers up at
+1.0, and set below value 64 runs the bend the other way.

For example, a sync sound swept from the pitch bend wheel, all among the favorites of Recall Factory #9 on the editor's
Controls tab: Mixer 2 Level 1 down and Level 2 up (CC#42 = 4, CC#20 = 124) put Osc 2 alone on the
mixer, Osc 2 Sync Sw on (CC#112 = 124) syncs it to Osc 1, and Pitch 1 Out 1 Bend Sw off (CC#119 = 4)
keeps Osc 1 on the note while the wheel bends Osc 2 alone, an octave up at the top at the power-up
Bend Amt; Osc 2 Pitch Coarse (CC#85) sets where the sweep starts, and the filters, on Out 1, stay
on the note too.

The LFO goes straight to the oscillator, on Pitch Mod 2 In and PW Mod 2 In, and to the filters, where Mod 2 Amt (CC#25) powers up at 0.0 and
leaves the cutoff alone until it is turned up. The envelope moves the cutoff by Mod 1 Amt
(CC#24), which powers up at 0.2 (value 28), two octaves up from Cutoff (CC#74) at its
peak; the cutoff powers up at 0.7 (value 88). Osc 1 Pitch Mod 2 Amt (CC#13) takes the
LFO to the pitch and powers up at 0.0; at its top, value 124, with Osc 1 Pitch Mod 2 Pol at +0.2,
the LFO at full level swings the pitch an octave either way. Osc 1 PW Mod 2 Amt (CC#103) takes it
to the pulse width and powers up at 0.0. LFO 1 Level powers up at 1.0, so CC#13 alone sets the
vibrato, from none to an octave. The pitch from Pitch 1 reaches the filters too, on their Pitch In, for keyboard tracking: CC#9
(Pitch Amt) at its top has the cutoff follow the note a semitone for a semitone,
unmoved at note 60. Pitch Amt powers up at 0.0 (value 4), so the cutoff stays where CC#74 puts
it whatever the note until CC#9 is turned up; Pitch Pol, with no CC, powers up at +1.0, and set
below value 64 runs the tracking the other way.
The envelope reaches the oscillator too, on Osc 1 Pitch Mod 1 In and PW Mod 1 In, for a pitch envelope: Pitch Mod 1
Amt (CC#89) and PW Mod 1 Amt (CC#8) power up at 0.0, with it off. Each modulation depth spans the
whole range of what it moves, so bringing a source down to a musical depth is left to the patch
rather than built into the modules.

Mixer 2 sums the audio ahead of the filters: Osc 1 on In 1, Osc 2 on In 2, Osc 1's sub on In 3 and
Noise 1's Out on In 4, each at its own level: Level 1 (CC#42) powers up at 0.5, so the default patch plays Osc 1 at half
level, with room for the others, and Level 2 (CC#20), Level 3 (CC#21) and Level 4 (CC#23) at 0.0, so Osc 2, the sub and the
noise are silent until they are turned up. Osc 2 plays the note from Pitch 1 as Osc
1 does, tuned against it by its own Pitch Coarse (CC#85) and Pitch Fine (CC#76), 10 cents sharp at
power-up for a slow beat once it is turned up. Its Wave is its own as well, on CC#104 beside Osc 1's on CC#102. It
follows Osc 1 in its pitch modulation: its Pitch Mod Amts are on Osc 1's CCs, so one CC moves
both; its PW and PW Mod Amts have no CC.

Filter 1 and Filter 2 run in series, one low pass of the fourth order (24 dB/oct): the two are on
the same CCs and power up alike, so each of those CCs moves both, but for the Resonance:
Filter 2's, on CC#71, powers up at Q 4.0, and Filter 1's, with no CC, at its bottom, Q 0.71, so that
the resonant peak is Filter 2's. Each filter takes Audio In 1 and Audio In 2 at Gain 1 and Gain 2, which have no CC and
power up at unity, but Filter 1's Gain 2, unrouted, and Filter 2's Gain 1, on Mixer 2, at 0.0: turned up, with Filter 2 Gain 2 down
and Amp 1 Gain 1 up, it sets the filters in parallel. The factory programs #10 and #11 keep this
wiring, with Filter 1 a high pass on CCs of its own (see "Filter 1 and Filter 2" in [spms1_patching.md](spms1_patching.md)). Amp 1 takes Filter 1 on Audio In 1 at Gain 1, which has no CC and powers up at
0.0, silent, and Filter 2 on Audio In 2 at Gain 2, on CC#15.

The voice is mono up to the amp. The chorus takes it and puts out a left and a right, the delay
takes the two sides and keeps them apart, and its two outputs are the two sides of the final
output.

None of this is fixed. NRPN rewrites the run order, every arrow above, and which CC feeds each
parameter: see [Patching](./spms1_patching.md).


Documents
---------

- [Patching](./spms1_patching.md): the run order, the filters, Chorus 1 and Delay 1 in detail, and
  editing the patch by NRPN, with its tables, ranges, examples and notes
- [Scripting](./spms1_scripting.md): scripts in Ruby that play the synth and change the MIDI, for the browser and the device
- [Development](./spms1_development.md): the debug print, the PC simulators, adding a module, the
  load estimate, GitHub Actions, updating Spinel and checking the generated code
- [MIDI Implementation Chart](./spms1_midi_chart.md)


SPMS-1 (type-2) License
-----------------------

```
MIDI Synthesizer SPMS-1 (type-2) by ISGK Instruments (Ryo Ishigaki) is marked with CC0 1.0.
To view a copy of this license, visit https://creativecommons.org/publicdomain/zero/1.0/
```

- Target files: all the files in this folder ("spms1_type2"), except those of the other software listed below
  (Spinel, mruby, and mruby/c) and the license texts ("bin/licenses" and "web/licenses")
    - "spms1_web_synth.js", "spms1_web_script.js" and the UF2 files in "bin" are built from these files, and also contain other software under their own
      licenses (see below)


Spinel License
--------------

```
Copyright (c) 2024- Yukihiro Matsumoto (matz@ruby.or.jp)

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, sublicense,
and/or sell copies of the Software, and to permit persons to whom the
Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
DEALINGS IN THE SOFTWARE.
```

- Base Release: 2026.12.22.1 <https://github.com/matz/spinel/tree/2026.12.22.1>
- Target files: `spms1/spinel_rt*.h*`, `spms1/mruby_*.*`, `spms1/unicase.*`, `spms1/sp_*.*`, `spms1/re_*.*`, `spms1/spnl/**`, `spms1/sprs/**`, `sim_spinel/win32/**`, `spinel_mcu/*`
    - Note: Some files for runtime are modified for MCU by ISGK Instruments (Ryo Ishigaki)


mruby License
-------------

```
Copyright (c) 2010- mruby developers

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, sublicense,
and/or sell copies of the Software, and to permit persons to whom the
Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
DEALINGS IN THE SOFTWARE.
```

- Target files: `spms1/re_*.*`, `spms1/unicase.*`, `spms1/mruby_bigint*.*`, `spms1/mruby_dtoa*.*`, and `spms1/sp_bigint.h`, which Spinel took from mruby; and `spms1/src/mruby/*`
  (some parts are Spinel's own)


mruby/c License
---------------

```
BSD 3-Clause License

Copyright (C) 2015-     Kyushu Institute of Technology All right reserved.
Copyright (C) 2015-2026 Shimane IT Open-Innovation Center.All right reserved.
Copyright (C) 2026-     Shimane Institute for Industrial Technology.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice, this
   list of conditions and the following disclaimer.

2. Redistributions in binary form must reproduce the above copyright notice,
   this list of conditions and the following disclaimer in the documentation
   and/or other materials provided with the distribution.

3. Neither the name of the copyright holder nor the names of its
   contributors may be used to endorse or promote products derived from
   this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

- Base Commit: 1060f51 <https://github.com/mrubyc/mrubyc/tree/1060f51>
- Target files: `spms1/src/mrubyc/*`
    - Note: `vm_config.h` and `hal.h` are modified for this sketch, and some functions of the other files are marked to
      go in RAM (`MRBC_RAM_FUNC`), by ISGK Instruments (Ryo Ishigaki)
    - The UF2 files and SPMS-1 Web up to v0.16.0 contain mruby/c, and so do the UF2 files
      since v0.18.0, for the scripts, and "spms1_web_script.js"


Licenses of Other Software in the UF2 Files
-------------------------------------------

- The UF2 files in "bin" also contain the following software under their own licenses, which are in "bin/licenses":
    - [Arduino-Pico](https://github.com/earlephilhower/arduino-pico) (with ArduinoCore-API): LGPL 2.1
    - [Raspberry Pi Pico SDK](https://github.com/raspberrypi/pico-sdk): BSD 3-Clause
    - [TinyUSB](https://github.com/hathach/tinyusb) and [Adafruit TinyUSB Library for Arduino](https://github.com/adafruit/Adafruit_TinyUSB_Arduino): MIT
    - [newlib](https://sourceware.org/newlib/): BSD and others
    - They can be built again with other versions of these, from the sketch (see [Required Software for Modification](#required-software-for-modification))
- SPMS-1 Web ("spms1_web_synth.js") also contains parts of the C library of Emscripten (Emscripten and musl). Their licenses are in
  "web/licenses", and at the beginning of the file

- "spms1_web_script.js" also contains the compiler of mruby (mruby-compiler and Prism, MIT), and the same parts. Their licenses are in
  "web/licenses", and at the beginning of the file