// The main thread part of the scripts of SPMS-1 Web (a trial): "Spms1WebScript" compiles a script, in Ruby, and runs it
// on mruby/c in a Web Worker, for the Script tab of SPMS-1 (type-2) Editor, which loads this file as the tab is opened.
// "spms1_web_script_build.js" generates "spms1_web_script.js" from this file
// (with the WebAssembly binaries and the worker embedded, so that it works with "file://" too)

(function() {
  const MRBC_BASE64   = /*@MRBC_BASE64@*/"";
  const VM_BASE64     = /*@VM_BASE64@*/"";
  const WORKER_SOURCE = /*@WORKER_SOURCE@*/"";
  const LIBRARIES     = /*@LIBRARIES@*/"";

  function decodeBase64(base64) {
    const binary = atob(base64);
    const bytes = new Uint8Array(binary.length);
    for (let i = 0; i < binary.length; i++) {
      bytes[i] = binary.charCodeAt(i);
    }
    return bytes;
  }

  const mrbc = decodeBase64(MRBC_BASE64);
  const vm = decodeBase64(VM_BASE64);
  const workerUrl = URL.createObjectURL(new Blob([WORKER_SOURCE], { type: "text/javascript" }));

  function open(command, onMessage) {
    const worker = new Worker(workerUrl);
    worker.onmessage = event => onMessage(event.data);
    worker.onerror = event => onMessage({ type: "error", text: event.message || "The worker cannot be started" });
    worker.postMessage(Object.assign({ mrbc, vm, libraries: LIBRARIES }, command));
    return worker;
  }

  let running = null;

  function stop() {
    if (running) running.terminate();
    running = null;
  }

  window.Spms1WebScript = {
    // format: "mrb", or "c", the source of an array for the sketch; resolves to the bytes, or rejects with what is wrong
    compile(source, format) {
      return new Promise((resolve, reject) => {
        const worker = open({ command: "compile", source, format }, message => {
          worker.terminate();
          if (message.type === "compiled") resolve(message.data);
          else reject(new Error(message.text));
        });
      });
    },
    // onMessage takes those of the worker (see "spms1_web_script_worker.js")
    run(source, inputs, onMessage) {
      stop();
      const worker = open({ command: "run", source, inputs }, message => {
        if (worker !== running) return;
        if (message.type === "ended" || message.type === "error") stop();
        onMessage(message);
      });
      running = worker;
    },
    input(message) {
      if (running) running.postMessage(message);
    },
    stop,
    isRunning: () => running !== null,
  };
})();
