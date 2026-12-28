# mruby/c, as SPMS-1 takes it

The VM that runs the scripts in Ruby, and can run the phrase, `spms1_phrase.rb`, in the simulators and SPMS-1 Web (see `../../spms1_script_mrubyc.c`): the sources of
[mruby/c](https://github.com/mrubyc/mrubyc) at commit 1060f51 (2026-12-18), `src/` with the files
its `make autogen` generates (with mrbc from mruby 4.1.1, as mruby/c ships them), under its license (`LICENSE`, BSD 3-Clause).

Changed here: `vm_config.h`, the settings of the sketch at its top (one VM, no timer, no Float but for the scripts,
NDEBUG), `symbol.c`, an abort as its table is full, and `hal.h`, SPMS-1's own, after mruby/c's `hal/minimal.h`.
