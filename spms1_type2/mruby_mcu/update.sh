#!/bin/sh
# Makes spms1/src/mruby of a checkout of mruby, as its amalgamation (two files, for the Arduino IDE, which builds
# the sources in "src"), with the settings of SPMS-1 (spms1_mruby_config.h) before each
#
#   sh mruby_mcu/update.sh MRUBY_FOLDER   (4.1.1 made the one kept; `rake` run in it before, for mrbc)
set -e
cd "$(dirname "$0")/.."
here=$(pwd)
mruby=$(cd "$1" && pwd)
(cd "$mruby" && MRUBY_CONFIG="$here/mruby_mcu/build_config.rb" rake amalgam)
from="$mruby/build/spms1/amalgam"
to=spms1/src/mruby
mkdir -p "$to"
{ echo '#include "spms1_mruby_config.h"'; cat "$from/mruby.h"; } > "$to/mruby.h"
{ echo '#include "spms1_mruby_config.h"'
  echo '#if SPMS1_TEST_SEQUENCER_VM == SPMS1_TEST_SEQUENCER_VM_MRUBY  /* or else nothing is built */'
  # Without flatten on the VM's function: with all of mruby in one file, gcc would inline all of it there,
  # and run out of memory
  sed 's/^#define MRB_FLATTEN __attribute__((flatten))$/#define MRB_FLATTEN/' "$from/mruby.c"
  echo '#endif'; } > "$to/mruby.c"
cp "$mruby/LICENSE" "$to/LICENSE"
echo "Wrote $to"
