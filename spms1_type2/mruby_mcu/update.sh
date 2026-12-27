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
  echo '#if SPMS1_SCRIPT_VM == SPMS1_SCRIPT_VM_MRUBY  /* or else nothing is built */'
  # Without flatten on the VM's function: with all of mruby in one file, gcc would inline all of it there,
  # and run out of memory
  # And with the memory from spms1_script_mruby.c, in place of malloc
  sed -e 's/^#define MRB_FLATTEN __attribute__((flatten))$/#define MRB_FLATTEN/' \
    -e 's/^mrb_basic_alloc_func(void \*p, size_t size)$/__attribute__((weak)) &/' "$from/mruby.c"
  # The port of mruby-task, of which SPMS-1 uses only the stop between two instructions (mrb->task.switching)
  cat <<'EOS'

/* ======== The port of mruby-task for SPMS-1: no ticks ======== */
void mrb_hal_task_init(mrb_state *mrb) { (void)mrb; }
void mrb_hal_task_final(mrb_state *mrb) { (void)mrb; }
void mrb_task_enable_irq(void) {}
void mrb_task_disable_irq(void) {}
void mrb_hal_task_idle_cpu(mrb_state *mrb) { (void)mrb; }
void mrb_hal_task_sleep_us(mrb_state *mrb, mrb_int us) { (void)mrb; (void)us; }
EOS
  echo '#endif'; } > "$to/mruby.c"
cp "$mruby/LICENSE" "$to/LICENSE"
echo "Wrote $to"
