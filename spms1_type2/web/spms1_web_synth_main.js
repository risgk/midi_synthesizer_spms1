// The main thread part of SPMS-1 Web: "Spms1WebSynth.output" is a virtual MIDI output
// (with "id", "name" and "send()", the same as MIDIOutput of Web MIDI API) for SPMS-1 (type-2) Editor.
// "spms1_web_build.js" generates "spms1_web_synth.js" from this file
// (with the WebAssembly binary and the AudioWorkletProcessor embedded, so that it works with "file://" too)

(function() {
  const SPMS1_WEB_VERSION = /*@SPMS1_WEB_VERSION@*/"";
  const WASM_BASE64       = /*@WASM_BASE64@*/"";
  const PROCESSOR_SOURCE  = /*@PROCESSOR_SOURCE@*/"";

  const MAX_PENDING_MESSAGES = 4096;

  let context  = null;
  let node     = null;
  let notice   = null;
  let analyser = null;  // For the Scope tab of the editor: what the synth sends to the speakers
  const pendingMessages = [];  // The MIDI messages before the AudioWorkletNode is ready

  function decodeBase64(base64) {
    const binary = atob(base64);
    const bytes = new Uint8Array(binary.length);
    for (let i = 0; i < binary.length; i++) {
      bytes[i] = binary.charCodeAt(i);
    }
    return bytes;
  }

  // Browsers start the audio only after a user gesture (e.g. a click, a tap, or a key press)
  function resume() {
    if (context && (context.state !== "running")) {
      context.resume();
    }
  }

  // Shows a notice while the audio is not started (e.g. when only a MIDI keyboard is played)
  function updateNotice() {
    const suspended = (context !== null) && (context.state === "suspended");
    if (suspended && (notice === null)) {
      notice = document.createElement("div");
      notice.textContent = "SPMS-1 Web: Click (or tap) to start the audio";
      notice.style.cssText = "position: fixed; bottom: 8px; left: 50%; transform: translateX(-50%); z-index: 1000;" +
                             "padding: 8px 16px; border-radius: 4px; background: #E0115F; color: #ffffff;" +
                             "font-weight: bold; cursor: pointer; box-shadow: 0 2px 6px rgba(0, 0, 0, 0.4);";
      notice.addEventListener("click", resume);
      document.body.appendChild(notice);
    }
    if (notice !== null) {
      notice.style.display = suspended ? "block" : "none";
    }
  }

  async function start() {
    try {
      // The SPMS-1 synth runs at 48 kHz (no resampling at 48 kHz)
      context = new AudioContext({ sampleRate: 48000, latencyHint: "interactive" });
    } catch (e) {
      context = new AudioContext({ latencyHint: "interactive" });
    }
    ["pointerdown", "touchend", "keydown"].forEach(function(type) {
      document.addEventListener(type, resume, true);
    });
    context.addEventListener("statechange", updateNotice);
    updateNotice();

    // A data URL (Chrome cannot load a Blob URL with "file://"), or a Blob URL (if a data URL fails)
    try {
      await context.audioWorklet.addModule("data:text/javascript;charset=utf-8," + encodeURIComponent(PROCESSOR_SOURCE));
    } catch (e) {
      const url = URL.createObjectURL(new Blob([PROCESSOR_SOURCE], { type: "text/javascript" }));
      try {
        await context.audioWorklet.addModule(url);
      } finally {
        URL.revokeObjectURL(url);
      }
    }

    node = new AudioWorkletNode(context, "spms1-web-synth", {
      numberOfInputs: 0,
      numberOfOutputs: 1,
      outputChannelCount: [2],
      processorOptions: { wasmBytes: decodeBase64(WASM_BASE64) },
    });
    node.port.onmessage = function(event) {
      if (event.data && event.data.error) {
        console.log(SPMS1_WEB_VERSION + " stopped - " + event.data.error);
      }
    };
    node.connect(context.destination);
    analyser = context.createAnalyser();
    analyser.fftSize = 16384;
    analyser.smoothingTimeConstant = 0;
    node.connect(analyser);

    pendingMessages.forEach(function(data) { node.port.postMessage(data); });
    pendingMessages.length = 0;
    console.log(SPMS1_WEB_VERSION + " ready (" + context.sampleRate + " Hz)");
  }

  // Prepares the audio without sending anything (e.g. when the editor opens, or MIDI Out is changed, with SPMS-1 Web
  // chosen in MIDI Out), so that the notice is shown at once while the audio is not started, whatever the editor sends
  function prepare() {
    if (!context) {
      start().catch(function(e) { console.log("Failed to start SPMS-1 Web - " + e); });
    }
  }

  let outputGain = 1;  // That of the output that sent last

  function post(message) {
    if (node) {
      node.port.postMessage(message);
    } else if (pendingMessages.length < MAX_PENDING_MESSAGES) {
      pendingMessages.push(message);
    }
  }

  // The outputs for MIDI Out: as the device sounds, and 6 dB louder (x 2, with a soft clip above
  // -2 dBFS), for a level closer to that of other sounds (e.g. of a Web browser); the one that
  // sends sets the gain
  function makeOutput(id, name, gain) {
    return {
      id: id,
      name: name,
      isSpms1WebSynth: true,
      // The bytes of one or more MIDI messages in a row (an NRPN is sent as three CCs at once)
      send: function(data) {
        if (outputGain !== gain) {
          outputGain = gain;
          post({ outputGain: gain });
        }
        post(Array.from(data));

        prepare();
        resume();
      },
    };
  }

  // Starts or stops the sequencer in Ruby (mruby/c), which plays merged with the MIDI sent
  function setSequencer(on) {
    post({ sequencer: on });
    prepare();
    resume();
  }

  const output     = makeOutput("spms1-web-synth", "SPMS-1 Web (Built-in)", 1);
  const outputLoud = makeOutput("spms1-web-synth-6db", "SPMS-1 Web (Built-in, +6 dB)", 2);

  window.Spms1WebSynth = { version: SPMS1_WEB_VERSION, output: output, outputs: [output, outputLoud], prepare: prepare, setSequencer: setSequencer,
                           getAnalyser: function() { return analyser; } };
})();
