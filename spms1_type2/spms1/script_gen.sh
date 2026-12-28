#!/bin/sh
# Compiles the phrase in Ruby (spms1_phrase.rb, on the class of the gem, picoruby-spms1_type2/mrblib/spms1.rb) to mruby bytecode, as the C array that
# spms1_script_mrubyc.c and spms1_script_mruby.c load (spms1_phrase_bytecode.c), with mrbc from mruby 4.x (4.1.1 made the one
# kept; mruby/c reads RITE0400) on the PATH (or MRBC=/path/to/mrbc). Run after each change to them.
set -e
cd "$(dirname "$0")"
mrbc=${MRBC:-mrbc}
"$mrbc" --remove-lv -Bspms1_phrase_bytecode -o spms1_phrase_bytecode.c ../picoruby-spms1_type2/mrblib/spms1.rb spms1_phrase.rb
"$mrbc" --remove-lv -Bspms1_script_bytecode -o spms1_script_bytecode.c ../picoruby-spms1_type2/mrblib/spms1.rb spms1_script.rb spms1_script_default.rb
echo "Wrote spms1/spms1_phrase_bytecode.c and spms1_script_bytecode.c"
