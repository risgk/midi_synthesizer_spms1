#!/bin/sh
# Compiles the sequencer in Ruby (spms1_sequencer.rb) to mruby bytecode, as the C array that
# spms1_sequencer.c loads (spms1_sequencer_bytecode.c), with mrbc from mruby 4.x (4.1.1 made the one
# kept; mruby/c reads RITE0400) on the PATH (or MRBC=/path/to/mrbc). Run after each change to it.
set -e
cd "$(dirname "$0")"
mrbc=${MRBC:-mrbc}
"$mrbc" --remove-lv -Bspms1_sequencer_bytecode -o spms1_sequencer_bytecode.c spms1_sequencer.rb
echo "Wrote spms1/spms1_sequencer_bytecode.c"
