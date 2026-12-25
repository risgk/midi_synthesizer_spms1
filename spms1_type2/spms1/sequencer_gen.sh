#!/bin/sh
# Compiles the sequencer in Ruby (spms1_sequencer.rb, on spms1_synth.rb) to mruby bytecode, as the C array that
# spms1_sequencer_mrubyc.c and spms1_sequencer_mruby.c load (spms1_sequencer_bytecode.c), with mrbc from mruby 4.x (4.1.1 made the one
# kept; mruby/c reads RITE0400) on the PATH (or MRBC=/path/to/mrbc). Run after each change to them.
set -e
cd "$(dirname "$0")"
mrbc=${MRBC:-mrbc}
"$mrbc" --remove-lv -Bspms1_sequencer_bytecode -o spms1_sequencer_bytecode.c spms1_synth.rb spms1_sequencer.rb
echo "Wrote spms1/spms1_sequencer_bytecode.c"
