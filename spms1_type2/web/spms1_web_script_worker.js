// Compiles a script of the user, in Ruby, with mrbc of mruby, and runs it on mruby/c, in a Web Worker: a part of
// "spms1_web_script.js" (see "spms1_web_script_main.js"). A worker compiles or runs once, and is terminated to stop.
//
// The messages to it: { command: "compile" or "run", ... } first, then the inputs, { pin, value }, { address, register, value }
// and { midi: [status, data 1, data 2] }.
// From it: { type: "print", "error", "compiled", "started", "midi-started", "midi-in", "midi", "device", "output", "i2c", "ended" }

"use strict";

(function() {
  const RUNS_MAX = 16;             // In a row, before the messages are taken
  const MIDI_BYTES_MAX = 256;      // What the synth takes at once, and how fast it takes more
  const MIDI_BYTES_PER_MS = 10;
  const USED_PINS = [23, 24, 29];  // Those that Pico 2 has no pin for
  let audioPins = 1 << 9 | 1 << 10 | 1 << 11 | 1 << 22;  // Those of the audio output, bit by bit: I2S of the sketch, until SPMS1.new chooses
  let uartPins = [];               // TX and RX of UART MIDI, from SPMS1::MIDIIn.new or UART.new on
  const GPIO_OUT = 0x02, GPIO_PULL_DOWN = 0x10;

  const inputs = new Map();        // By pin: 0 or 1, or 0 to 4095
  const outputs = new Map();       // By pin: what was written last
  // The I2C devices on the screen, by address: their registers, and the one selected
  const i2cDevices = new Map([[0x43, { registers: new Uint8Array(256) }], [0x46, { registers: new Uint8Array(256) }]]);
  i2cDevices.forEach(device => { device.selected = 0; device.shown = false; });

  let exports = null;
  let midiBytes = MIDI_BYTES_MAX, midiTime = 0;
  let printed = "";
  let midiOpen = false;
  const decoder = new TextDecoder();

  const post = message => self.postMessage(message);
  const bytesAt = (pointer, size) => new Uint8Array(exports.memory.buffer, pointer, size);
  const nowUs = () => performance.now() * 1000 >>> 0;

  // The text printed goes out once a run, however many lines it is
  function flushPrint() {
    if (printed === "") return;
    post({ type: "print", text: printed.replace(/^Exception\(vm_id=\d+\): /gm, "") });
    printed = "";
  }

  const isUsed = pin => USED_PINS.includes(pin) || uartPins.includes(pin) || (audioPins >>> pin & 1) === 1;

  function hardware(what, a, b, c) {
    switch (what) {
    case 0:  // GPIO
      if (a < 0 || a > 29 || isUsed(a)) return -1;
      if (b & GPIO_OUT) {
        outputs.set(a, 0);
        post({ type: "device", kind: "led", pin: a });
      } else {
        if (!inputs.has(a)) inputs.set(a, (b & GPIO_PULL_DOWN) ? 0 : 1);  // With no pull, as one with a pull-up of its own
        post({ type: "device", kind: "button", pin: a, idle: inputs.get(a) });
      }
      return 0;
    case 1:
      return outputs.has(a) ? outputs.get(a) : (inputs.get(a) || 0);
    case 2:
      if (outputs.get(a) !== b) {
        outputs.set(a, b);
        post({ type: "output", pin: a, level: b ? 1 : 0 });
      }
      return 0;
    case 3:  // ADC
      if (a < 26 || a > 28) return -1;
      if (!inputs.has(a)) inputs.set(a, 2048);
      post({ type: "device", kind: "knob", pin: a, value: inputs.get(a) });
      return 0;
    case 4:
      return inputs.get(a) || 0;
    case 5: {  // PWM
      if (a < 0 || a > 29 || isUsed(a)) return -1;
      if (!outputs.has(a)) post({ type: "device", kind: "led", pin: a });
      const level = b > 0 ? Math.min(1, Math.max(0, c / 10000)) : 0;
      if (outputs.get(a) !== level) {
        outputs.set(a, level);
        post({ type: "output", pin: a, level });
      }
      return 0;
    }
    case 6: {  // I2C
      const usable = (pin, last) => pin >= 0 && pin <= 28 && !isUsed(pin) && (pin & 3) === a * 2 + last;
      return a === 1 && b < 0 && c < 0 || usable(b, 0) && usable(c, 1) ? 0 : -1;
    }
    case 7:  // The audio output, here only its pins
      if ([...USED_PINS, ...uartPins, 25, ...inputs.keys(), ...outputs.keys()].some(pin => a >>> pin & 1)) return -1;
      audioPins = a;
      return 0;
    case 8: {  // UART MIDI, here only its pins, -1 for the usual one
      const pins = [a < 0 ? uartPins[0] ?? 4 : a, b < 0 ? uartPins[1] ?? 5 : b];
      const had = [25, ...inputs.keys(), ...outputs.keys()];
      const free = pin => uartPins.includes(pin) || pin <= 28 && !isUsed(pin) && !had.includes(pin);
      if (pins[0] === pins[1] || !pins.every(free)) return -1;
      uartPins = pins;
      post({ type: "midi-started" });
      return 0;
    }
    }
    return -1;
  }

  function i2cDevice(address) {
    const device = i2cDevices.get(address);
    if (device && !device.shown) {
      device.shown = true;
      post({ type: "device", kind: "i2c", address });
    }
    return device;
  }

  const imports = {
    js_now_us: () => nowUs() | 0,
    js_print(pointer, size) {
      printed += decoder.decode(bytesAt(pointer, size), { stream: true });
    },
    js_abort() {
      throw new Error("Out of memory (mruby/c has 32 KB here, as on the device)");
    },
    js_midi(pointer, size) {
      midiBytes -= size;
      post({ type: "midi", data: Array.from(bytesAt(pointer, size)) });
      return size;
    },
    js_midi_writable() {
      const time = performance.now();
      midiBytes = Math.min(MIDI_BYTES_MAX, midiBytes + (time - midiTime) * MIDI_BYTES_PER_MS);
      midiTime = time;
      return Math.max(0, Math.floor(midiBytes));
    },
    js_hw: hardware,
    js_i2c_write(unit, address, pointer, size) {
      const device = i2cDevice(address);
      if (!device) return -1;
      if (size === 0) return 0;
      const data = Array.from(bytesAt(pointer, size));
      device.selected = data[0];
      if (size > 1) {
        for (let i = 1; i < size; i++) device.registers[(data[0] + i - 1) & 0xFF] = data[i];
        post({ type: "i2c", address, register: data[0], data: data.slice(1) });
      }
      return size;
    },
    js_i2c_read(unit, address, pointer, size) {
      const device = i2cDevice(address);
      if (!device) return -1;
      const data = bytesAt(pointer, size);
      for (let i = 0; i < size; i++) data[i] = device.registers[(device.selected + i) & 0xFF];
      return size;
    },
  };

  async function compile(command) {
    const errors = [];
    const mrbc = await self.createMrbc({
      wasmBinary: command.mrbc,
      print: text => errors.push(text),
      printErr: text => errors.push(text),
    });
    const files = command.libraries.concat([{ name: "script.rb", text: command.source }]);
    files.forEach(file => mrbc.FS.writeFile("/" + file.name, file.text));
    const names = files.map(file => "/" + file.name);
    const options = command.format === "c" ? ["-Bspms1_script_bytecode"] : [];
    const result = mrbc.callMain(["--remove-lv", ...options, "-o", "/out", ...names]);
    if (result !== 0) {
      throw new Error(errors.join("\n").replace(/^\/script\.rb:(\d+):(\d+): /gm, "Line $1: ") || "It cannot be compiled");
    }
    return mrbc.FS.readFile("/out");
  }

  let timer = 0;
  const channel = new MessageChannel();  // To come back at once, after the messages: a timer takes 4 ms
  channel.port1.onmessage = run;

  function run() {
    try {
      let result = 0;
      for (let i = 0; i < RUNS_MAX && result === 0 && exports.script_wait_us() <= 0; i++) result = exports.script_run();
      flushPrint();
      if (!midiOpen && exports.script_midi_is_open()) {
        midiOpen = true;
        post({ type: "midi-in" });
      }
      if (result !== 0) {
        post({ type: "ended", failed: result === 2 });
        return;
      }
      const wait = exports.script_wait_us();
      if (wait <= 0) channel.port2.postMessage(0);
      else timer = setTimeout(run, wait / 1000);
    } catch (e) {
      flushPrint();
      post({ type: "error", text: String(e.message || e) });
    }
  }

  async function start(command) {
    const bytecode = await compile(command);
    if (command.command === "compile") {
      post({ type: "compiled", data: bytecode });
      return;
    }
    const instance = await WebAssembly.instantiate(command.vm, { env: new Proxy(imports, { get: (all, name) => all[name] || (() => 0) }),
                                                                 wasi_snapshot_preview1: new Proxy({}, { get: () => () => 0 }) });
    exports = instance.instance.exports;
    if (exports._initialize) exports._initialize();
    if (bytecode.length > exports.script_buffer_size()) throw new Error("The script is too large");
    bytesAt(exports.script_buffer(), bytecode.length).set(bytecode);
    midiTime = performance.now();
    if (exports.script_start() !== 0) throw new Error("mruby/c cannot load the bytecode");
    post({ type: "started", size: bytecode.length, memory: exports.script_memory_used() });
    run();
  }

  self.onmessage = event => {
    const message = event.data;
    if (message.command) {
      (message.inputs || []).forEach(take);
      start(message).catch(e => post({ type: "error", text: String(e.message || e) }));
    } else {
      take(message);
    }
  };

  function take(input) {
    if (input.midi) {
      const [status, data1 = 255, data2 = -1] = input.midi;  // As in the queue of the sketch
      if (exports) exports.script_midi_in(status, data1, data2);
    } else if (input.address !== undefined) {
      i2cDevices.get(input.address).registers[input.register] = input.value;
    } else {
      inputs.set(input.pin, input.value);
    }
  }
})();
