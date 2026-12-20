#!/bin/sh
# Compiles the MIDI handlers in Ruby (spms1_control.rb) to mruby bytecode, as the C array that
# spms1_control.c loads (spms1_control_bytecode.c), with mrbc from mruby 4.x (4.1.1 made the one kept; mruby/c reads RITE0400) on the PATH (or
# MRBC=/path/to/mrbc). Run after each change to spms1_control.rb; the output is kept with the sketch,
# so building the sketch needs no mrbc.
set -e
cd "$(dirname "$0")"
mrbc=${MRBC:-mrbc}
"$mrbc" --remove-lv -Bspms1_control_bytecode -o spms1_control_bytecode.c spms1_control.rb
echo "Wrote spms1/spms1_control_bytecode.c"
