SPMS-1 (type-2) Web
===================

SPMS-1 Web: a software synthesizer version of SPMS-1 (type-2) that runs in a Web browser, built into
SPMS-1 (type-2) Editor ("spms1_editor.html")

- The signal processing is the same as SPMS-1 (type-2): "spms1_main.c", the Spinel output the sketch runs,
  and the Spinel runtime of the sketch are compiled to WebAssembly as they are
    - The output matches the PC build of the same "spms1_main.c" within the rounding of the math library
- Version: the same as SPMS-1 (type-2) (the title of "../README.md"), shown in the console of the Web browser
- "spms1_web_synth.js" (in the parent folder, next to "spms1_editor.html"): the built file
    - The WebAssembly binary (about 440 KB) and the AudioWorkletProcessor are embedded, so that it works
      both on a Web server (e.g. GitHub Pages) and with a local file ("file://")
    - Without this file, the editor works without SPMS-1 Web (MIDI Out to the devices only)
- "spms1_web_script.js" (in the parent folder too): the compiler (mrbc of mruby) and the VM (mruby/c) of the Script tab of the editor, a trial (see
  "Scripts in Ruby" in "../spms1_development.md"). Without this file, the tab cannot run a script


How to Use
----------

- Open "spms1_editor.html" (a local file, or on a Web server) with Google Chrome or Microsoft Edge (recommended)
- Select "SPMS-1 Web (Built-in)" in the list "MIDI Out"
    - Or "SPMS-1 Web (Built-in, +6 dB)": 6 dB louder (x 2), closer to other sounds, with a soft clip that rounds off the
      peaks above -2 dBFS
        - Without "+6 dB", it sounds as the device does (e.g. to compare with it)
        - With Amp 1 Gain 2 (or Amp 1 Distortion) turned well up, the peaks rounded off can be heard as distortion
    - The editor sends its whole patch (SysEx and CC values) to SPMS-1 Web when it is selected, and every change as it is made
- Play the soft keyboard of the editor, or a MIDI keyboard selected in "MIDI In"
    - Web browsers start the audio only after a user operation in the page (e.g. a click, a tap, or a key press),
      so click the page once before playing a MIDI keyboard (clicking the soft keyboard also starts the audio)
    - While the audio is not started, "SPMS-1 Web: Click (or tap) to start the audio" is shown at the bottom of the page
      (from when SPMS-1 Web is chosen in MIDI Out, e.g. as the editor opens with it chosen)
- Or play it from another page of the same Web browser, such as PRMC-1 Web
  (https://github.com/risgk/midi_controller_prmc1), with "Browser MIDI Link" selected in "MIDI In" here and in "MIDI Out" there
    - Both pages must be on the same site (e.g. GitHub Pages), or both must be local files
    - The timing depends on the Web browser: for a steadier tempo and sound, use the devices with MIDI
    - The messages come by BroadcastChannel, a standard feature of Web browsers, named "browser-midi-link",
      each as `{ data: [144, 60, 100] }`, an array of the bytes of one MIDI message. There is no ID of the
      sender or the receiver: every page listening to it receives all the messages
- MIDI Channel: 1, as SPMS-1 (type-2) (the other channels are kept but not played)
- Web browsers
    - Google Chrome, Microsoft Edge (Windows, Mac, Linux, Android): recommended
      (Web MIDI API, i.e. "MIDI In" and "MIDI Out" to the devices, needs a permission)
    - Firefox: Web MIDI API needs a permission (a site permission add-on)
    - Safari (Mac, iPhone, iPad) and all the Web browsers on iPhone and iPad: Web MIDI API is not supported,
      so MIDI devices cannot be used: play SPMS-1 Web by the soft keyboard of the editor (or by Browser MIDI Link, not
      tested there)
- Each window (tab) has its own SPMS-1 Web, which starts with the default patch of the sketch
    - A patch saved (Save to Device, or NRPN Save) is kept until the page is closed or reloaded, and
      Load (NRPN) or Program Change brings it back


Specifications
--------------

- The same as SPMS-1 (type-2) (MIDI, the patch in NRPN or SysEx, and the 48 kHz sampling rate), except:
    - Sampling rate: 48 kHz is requested to the Web browser (no resampling);
      at other sampling rates, the output is resampled (cubic Hermite interpolation)
    - The MIDI messages are kept until the next audio block (128 samples, about 2.7 ms at 48 kHz), and handled
      at the start of the synth's next buffer (64 samples), which reads them, as on the device
    - The MIDI handlers in Ruby ("../spms1/spms1_control.rb") are compiled by Spinel with the synth and run in its
      buffer, as on the device (see "MIDI in Ruby" in "../spms1_development.md")
    - `Spms1WebSynth.setPhrase(true)`, in the console of the browser, starts a phrase, in C, or in Ruby on mruby/c or mruby with
      `SPMS1_SCRIPT_VM=mrubyc` or `mruby` before the build (see "Phrase in C or Ruby" in "../spms1_development.md")
- How it runs: `spms1_web_run` ("spms1_web_main.c") never returns: it sets the synth up and makes
  one buffer after another (`sp_Spms1_s_process_buffer`), each sample written out through
  `write_to_audio_buffer`, which waits for room in the output on the device. Here the build runs
  Binaryen's Asyncify on the WebAssembly, so that `write_to_audio_buffer` can unwind the synth
  out to the AudioWorkletProcessor once a block is filled, and the next block rewinds it back to the
  same place. No SharedArrayBuffer (and no special HTTP headers) is needed
- `setjmp` takes the path of no exception, and `longjmp` (reached only by a raised exception) stops
  SPMS-1 Web with a message in the console: the synth raises nothing while it runs


How to Build
------------

- Requirements: [Emscripten](https://emscripten.org) (emcc, Binaryen, and Node.js; installed with emsdk) and Git
    - Built with Emscripten 6.0.12
- Install Emscripten (emsdk), once (in any folder, outside this repository):

```
git clone https://github.com/emscripten-core/emsdk.git
cd emsdk
./emsdk install 6.0.12
./emsdk activate 6.0.12
```

- On Windows (Command Prompt): `emsdk install 6.0.12` and `emsdk activate 6.0.12` (without "./")
- Set up the environment variables (PATH, etc.) in each new terminal:
    - Linux and macOS: `source <emsdk folder>/emsdk_env.sh`
    - Windows (Command Prompt): `<emsdk folder>\emsdk_env.bat`
- Regenerate "spms1_main.c" with Spinel first, if the .rb files are changed (see "../README.md")
- Build in this folder ("web"), and test (optional):

```
node spms1_web_build.js
node spms1_web_test.js
```

- The output: "../spms1_web_synth.js"
- "../spms1_web_script.js" is built by itself, with the folder of mruby 4.1.1 after `rake` in it (see "Phrase in C or Ruby" in
  "../spms1_development.md"): `MRUBY=<mruby folder> node spms1_web_script_build.js` (tried on Linux only)
- "spms1_web_stamp.js" marks both files with what is in them, where "../spms1_editor.html" loads them (`?v=0123abcd`), so that a Web browser does not
  go on with an older one that it kept. The build scripts run it, and so does the workflow as it commits the files
- GitHub Actions: "SPMS-1 (type-2) Build (UF2 and Web)" in "../../.github/workflows/spms1-type2.yml"
  builds both files and tests "spms1_web_synth.js" (and commits them with "commit_package")
- The source files
    - "spms1_web_main.c": the C API for the AudioWorkletProcessor, standing in for "spms1.ino"
      (the MIDI tables are the sketch's own "../spms1/spms1_midi_state.h", through "../spms1/spms1_synth_host.h", which keeps
      the MIDI bytes for the handlers in Ruby)
    - "spms1_web_compat.h": force-included ahead of the Spinel files, as "../sim_spinel/host_compat.h" is in the PC build
    - "spms1_web_synth_processor.js": the AudioWorkletProcessor (runs the WebAssembly)
    - "spms1_web_synth_main.js": the main thread part (the virtual MIDI output for the editor)
    - "spms1_web_build.js": the build script
    - "spms1_web_stamp.js": the marks of the built files in the editor
    - "spms1_web_script_build.js", "spms1_web_script.c", "spms1_web_script_worker.js" and "spms1_web_script_main.js": those of "spms1_web_script.js"
    - "licenses": the licenses of the software in the WebAssembly binary (Spinel, mruby, whose regexp engine and big integers are in
      Spinel's runtime, mruby/c if the phrase is built with it, and Emscripten and musl), which the build script puts at the beginning of "spms1_web_synth.js";
      and those of "spms1_web_script.js" (mruby-compiler, Prism, mruby, mruby/c, and Emscripten and musl), at the beginning of it
    - "spms1_web_test.js": the test of the built file with Node.js (plays a note at 48 kHz, 44.1 kHz, and 96 kHz,
      and checks the release, that the output does not depend on the block size, that a patch sent as NRPN is taken, and
      that a program saved is put back by Program Change, and one cleared is not)
- The Arduino IDE does not see this folder: it is outside the sketch folder, "spms1"
