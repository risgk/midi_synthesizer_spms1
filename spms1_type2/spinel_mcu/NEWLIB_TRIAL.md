# Trial: Spinel's own newlib port (`lib/newlib`) instead of the MCU's exclusions

Branch spinel-newlib, 2026-12-19, on Spinel master 7c3dca5. A trial: nothing here is wired into
`spinel_mcu/update.sh` or the simulators' builds yet.

## What was tried

The runtime files as Spinel ships them, without `spinel_mcu.patch`'s exclusions
(`#if 0`, `SPINEL_BARE_METAL`) and without `sp_cold_bare_metal.c`, with what Spinel's newlib port
(docs/newlib.md) gives a bare-metal board instead: its headers for what newlib leaves out, its
switches and table sizes (`sp_newlib_config.h`), `-DSP_NO_DIRENT`, and `sp_newlib.c`'s stand-ins.

Kept from the MCU's own changes: `#include` of "spinel_rt_mcu_head.h" and "spinel_rt_mcu_cold.h"
(less the `sp_stack_guard_init` stand-in: `sp_fiber.c` is built now), `SP_USE_FLOAT32` and
`SP_ONE_STRING` defaults in "sp_types.h", the `.inc` files under `_inc.h` names, and the unchecked
`Float#to_i` ("sp_alloc.h").

## What came out

- The sketch builds with arduino-cli and **no extra compiler flag**, once Spinel's newlib headers
  and its regexp shim are in folders of the sketch ("spnl", "sprs") and the runtime's `#include <X>`
  of those names is written `#include "spnl/X"` (41 files, by a script). The Arduino IDE has no way
  to add `-I` or `-include` for a sketch, so the include path cannot be used.
- The load is the same: estimated 1375 / 1377 us of 1333 us (sim_load), 2128 instructions a
  sample. Without the unchecked `Float#to_i`, 1426 us.
- The renders are the same, sample for sample (sim_render on Linux, the runtime built as above
  with the same `sp_newlib_config.h`): score_example, score_programs_example, patch_routing_example.
- Flash about 90 KB more (text 934 KB, 842 KB now: the regexp engine and what the exclusions left
  out, as far as `--gc-sections` keeps them), RAM about 57 KB less (bss 63 KB, 120 KB now: the
  newlib port's smaller tables, no one-character String cache).
- What the synth does not use raises as Ruby says where the board has no such thing
  (`Errno::ENOSYS`, `FiberError`), rather than being left out.

## What it needed beyond docs/newlib.md

- `clock_gettime`: newlib 4.6 (the Pico toolchain, pqt-gcc 5.0.0) defines `_POSIX_TIMERS` as 0
  in <sys/features.h> where it did not define it before (4.4, Debian's arm-none-eabi), so
  <time.h> declares `clock_gettime`, which its libc does not define, and Spinel's "time.h", which
  tests `#ifndef _POSIX_TIMERS`, gives none: the link fails. A weak definition reading
  `gettimeofday` was added to `sp_newlib.c` for the trial. (A candidate for Spinel's newlib port:
  it cannot be the header's `static inline`, which <time.h>'s declaration would contradict.)
- `sysconf`: `sp_newlib.c`'s weak `sysconf` fails every name. Spinel's build puts it in an archive
  after `-lc`, so the C library's own `sysconf` wins; the Arduino build compiles it as one more
  object, which takes the place of the C library's, and newlib's malloc, asking it the page size,
  then fails every `sbrk` ("out of memory" at start). The trial answers `_SC_PAGESIZE` (4096).
- `SP_NO_DIRENT` and the config header for `sp_newlib.c` too, which does not include "sp_types.h".

## Open

- The simulators on macOS and Windows (MinGW): the exclusions also kept out what MinGW lacks; the
  full runtime has not been built there.
- sim_render's check for dropped GC roots (`sp_gc_root_overflow`, from the patch's "sp_gc.h"
  hunks): Spinel spills them to the heap; the check would be kept or replaced.
- `spinel_mcu/update.sh` would copy the newlib headers and regexp shim and rewrite the includes,
  as it now writes the `_inc.h` headers.
