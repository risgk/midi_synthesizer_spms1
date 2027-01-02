// Tests "../spms1_web_synth.js" (the built file) with Node.js, running the embedded AudioWorkletProcessor as it is:
// - The default patch plays a note (at the sampling rates of the Web browsers), and is almost silent
//   (below -40 dB, i.e. no stuck notes) a while after the note off
// - The output does not depend on the block size (Asyncify unwinds and rewinds Spms1_main at any sample)
// - A patch sent as NRPN (several messages in one send) is taken
// - A patch saved as a program (NRPN Program and Save) is put back by Program Change, and one to a
//   program not saved, or cleared (NRPN Clear), puts Initial or a factory program on, #8 the factory program, and #0, not saved, the same as #8
// Usage (in this folder): node spms1_web_test.js

"use strict";

const fs = require("fs");
const path = require("path");

const source = fs.readFileSync(path.join(__dirname, "..", "spms1_web_synth.js"), "utf8");
const base64 = source.match(/WASM_BASE64\s*=\s*"([A-Za-z0-9+/=]+)"/)[1];
const processorSource = JSON.parse(source.match(/PROCESSOR_SOURCE\s*=\s*("(?:[^"\\]|\\.)*")/)[1]);
const wasmBytes = new Uint8Array(Buffer.from(base64, "base64"));

// Loads the AudioWorkletProcessor with the globals of AudioWorkletGlobalScope
function createProcessor(sampleRate) {
  let processorClass = null;
  class AudioWorkletProcessor {
    constructor() {
      this.port = { onmessage: null, postMessage: (data) => { this.messages.push(data); } };
      this.messages = [];
    }
  }
  const registerProcessor = (name, cls) => { processorClass = cls; };
  new Function("AudioWorkletProcessor", "registerProcessor", "sampleRate", processorSource)(
    AudioWorkletProcessor, registerProcessor, sampleRate);
  const processor = new processorClass({ processorOptions: { wasmBytes: wasmBytes } });
  processor.send = (bytes) => processor.port.onmessage({ data: bytes });
  return processor;
}

// Renders numFrames in blocks of blockSize, and returns the left and the right
function render(processor, numFrames, blockSize) {
  const left = new Float32Array(numFrames);
  const right = new Float32Array(numFrames);
  for (let offset = 0; offset < numFrames; offset += blockSize) {
    const n = Math.min(blockSize, numFrames - offset);
    const outL = new Float32Array(n);
    const outR = new Float32Array(n);
    processor.process([], [[outL, outR]]);
    left.set(outL, offset);
    right.set(outR, offset);
  }
  if (processor.messages.length > 0) {
    throw new Error(JSON.stringify(processor.messages));
  }
  return [left, right];
}

function peakOf([left, right]) {
  let peak = 0;
  for (let i = 0; i < left.length; i++) {
    if (!Number.isFinite(left[i]) || !Number.isFinite(right[i])) {
      throw new Error("Not finite output");
    }
    peak = Math.max(peak, Math.abs(left[i]), Math.abs(right[i]));
  }
  return peak;
}

let failed = false;
function check(ok, text) {
  failed = failed || !ok;
  console.log(text + (ok ? "" : " NG"));
}

// A note and its release
for (const sampleRate of [48000, 44100, 96000]) {
  const processor = createProcessor(sampleRate);
  render(processor, sampleRate / 10, 128);                     // 0.1 s
  processor.send([0x90, 60, 100]);
  const noteOnPeak = peakOf(render(processor, sampleRate, 128));     // 1 s
  processor.send([0x80, 60, 64]);
  render(processor, sampleRate * 3, 128);                      // 3 s (the release and the delay)
  const afterPeak = peakOf(render(processor, sampleRate / 10, 128)); // 0.1 s
  check((noteOnPeak > 0.01) && (noteOnPeak <= 1.0) && (afterPeak < 0.01),
        sampleRate + " Hz: peak " + noteOnPeak.toFixed(3) + ", after " + afterPeak.toFixed(4));
}

// The same output with any block size (the MIDI messages at the same frames)
function play(blockSize) {
  const processor = createProcessor(48000);
  const result = [];
  const events = [[0, [0x90, 48, 100]], [12000, [0xB0, 74, 20, 0xB0, 71, 100]], [24000, [0xE0, 0, 96]],
                  [36000, [0x80, 48, 0]], [48000, null]];
  let frame = 0;
  for (const [at, bytes] of events) {
    const [l] = render(processor, at - frame, blockSize);
    result.push(...l);
    frame = at;
    if (bytes) {
      processor.send(bytes);
    }
  }
  return result;
}
const reference = play(64);
for (const blockSize of [128, 37, 1000]) {
  const output = play(blockSize);
  const same = output.every((v, i) => Object.is(v, reference[i]));
  check(same, "Block size " + blockSize + ": " + (same ? "the same as 64" : "differs from 64"));
}

// A patch sent as NRPN (in one send, as the editor does): Output L and R from nothing
// (NRPN MSB 113, LSB 44 and 45 = SIGNAL_NONE) silences the default patch
{
  const level = (nrpn) => {
    const processor = createProcessor(48000);
    if (nrpn) {
      processor.send([0xB0, 99, 113, 0xB0, 98, 44, 0xB0, 6, 0, 0xB0, 99, 113, 0xB0, 98, 45, 0xB0, 6, 0,
                      0xB0, 101, 127, 0xB0, 100, 127]);
    }
    processor.send([0x90, 60, 100]);
    return peakOf(render(processor, 48000 / 2, 128));
  };
  const before = level(false);
  const after = level(true);
  check((before > 0.01) && (after === 0), "NRPN: peak " + before.toFixed(3) + " (default), " + after.toFixed(3) + " (no output)");
}

// The programs: a patch with no output (as above) saved as program #3, Initial put on (Reset), then
// Program Change #3 brings the silence back, #5, not saved, Initial, #8 the factory program, and #0, not saved, the same
{
  const processor = createProcessor(48000);
  const nrpn = (msb, lsb, value) => [0xB0, 99, msb, 0xB0, 98, lsb, 0xB0, 6, value];
  processor.send([...nrpn(117, 0, 127), ...nrpn(117, 4, 3), ...nrpn(113, 44, 0), ...nrpn(113, 45, 0),
                  ...nrpn(117, 2, 127), ...nrpn(117, 1, 127), ...nrpn(117, 0, 0), 0xB0, 101, 127, 0xB0, 100, 127]);
  render(processor, 48000 / 10, 128);                                // 0.1 s: saved while silent
  processor.send([0x90, 60, 100]);
  const before = peakOf(render(processor, 48000 / 2, 128));          // 0.5 s: Initial
  processor.send([0xC0, 3]);
  render(processor, 48000 / 10, 128);                                // 0.1 s: faded out, program #3 put back
  const program3 = peakOf(render(processor, 48000 / 5, 128));        // 0.2 s
  processor.send([0xC0, 5]);
  render(processor, 48000 / 10, 128);
  const program5 = peakOf(render(processor, 48000 / 5, 128));
  processor.send([0xC0, 8]);
  render(processor, 48000 / 10, 128);
  const program8 = peakOf(render(processor, 48000 / 5, 128));
  processor.send([0xC0, 5]);                                         // Initial between, so that #0 is a change
  render(processor, 48000 / 10, 128);
  processor.send([0xC0, 0]);
  render(processor, 48000 / 10, 128);
  const program0 = peakOf(render(processor, 48000 / 5, 128));
  processor.send([0xC0, 3]);
  render(processor, 48000 / 10, 128);
  const again = peakOf(render(processor, 48000 / 5, 128));
  // Clear (NRPN 117/5) program #3, the patch with no output still on: Program Change #3 puts the factory program #11 on
  processor.send([...nrpn(117, 0, 127), ...nrpn(117, 4, 3), ...nrpn(117, 5, 127), ...nrpn(117, 0, 0),
                  0xB0, 101, 127, 0xB0, 100, 127]);
  render(processor, 48000 / 10, 128);
  processor.send([0xC0, 3]);
  render(processor, 48000 / 10, 128);
  const cleared = peakOf(render(processor, 48000 / 5, 128));
  check((before > 0.01) && (program3 === 0) && (program5 > 0.01) && (program8 > 0.01) && (program8 !== program5) &&
        (Math.abs(program0 - program8) < Math.abs(program5 - program8) / 4) && (again === 0) && (cleared > 0.01),
        "Programs: peak " + before.toFixed(3) + " (Initial), " + program3.toFixed(3) + " (Program Change #3, no output), " +
        program5.toFixed(3) + " (#5, not saved), " + program8.toFixed(3) + " (#8, factory), " + program0.toFixed(3) + " (#0, not saved), " + again.toFixed(3) + " (#3 again), " +
        cleared.toFixed(3) + " (#3 after Clear)");
}

if (failed) {
  console.log("FAILED");
  process.exit(1);
}
console.log("OK");
