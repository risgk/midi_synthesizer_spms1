# Pull request for matz/spinel: opened as #16360

> [!NOTE]
> **OPENED** 2026-12-18 as https://github.com/matz/spinel/pull/16360 (the body below as posted).
> `sp-use-float32` is not posted.

One pull request: fork risgk/spinel, branch `sp-float-codegen`, one commit, on master ee26156
(2026-12-18). It finishes the rename of b2fbb7c09 ("Name the scalar types after spinel, not after
mruby", 2026-08-18), which meant to reach "the C the compiler emits". Whether to go on to a float
`sp_float` is left to the maintainers; `sp-use-float32` stays in the fork (below).

If #16360 conflicts with master: rebase `sp-float-codegen`, check, and force-push it to the fork.

---

## codegen: spell Float as the runtime defines it

### What this changes

Since b2fbb7c09 the generated C writes a Float as `sp_float` almost everywhere. A few places
still spell double themselves; they now leave it to `lib/sp_types.h`:

| Before | After | `sp_types.h` defines it as |
|---|---|---|
| `double` for a Float | `sp_float` | `double` |
| `0.5` | `SP_FLT(0.5)` | `0.5` |
| `DBL_EPSILON`, `DBL_MAX`, ... | `SP_FLT_EPSILON`, `SP_FLT_MAX`, ... (as mruby's `MRB_FLT_*`) | `DBL_EPSILON`, ... |
| `M_PI`, `M_E` | `SP_FLT_PI`, `SP_FLT_E` | `M_PI`, `M_E` |

With these definitions the C compiles to the same machine code. The C types of `ffi_func`,
`IO::Buffer` and Fiddle stay double.

Why: with the type decided in one header, a build can change what a Float is without touching
the compiler. Many boards that `lib/newlib` builds for have a single-precision FPU only
(Cortex-M4F/M33, ESP32-S3), where every double is done in software. This is a first step toward
letting such a build make `sp_float` a C float, as mruby's `MRB_USE_FLOAT32` does, which would be
much faster there.

### `make gate` (on this branch merged with current master)

On master 5280bfe, run as root:

```
Tests: 16587 pass, 2 fail, 1 error
FAIL: pkg.tmpdir.tmpdir_env_order
FAIL: pkg.tmpdir.tmpdir_expand_usable
ERR:  proc_iterator_rebound_self
plan-check: strict programs: 0 failures
Benchmarks: 75 pass, 0 fail, 0 error, 0 skip
Optcarrot: OK
Rubyboy: OK
rubyspec-gate: all 22 suites, all expected-PASS examples still pass
pkg-ondemand-test: 48 pass (rexml psych yaml date getoptlong observer)
compile-time-test: pass
method-table-check: pass (16788 programs, 1 did not compile; ...)
mcu-defines-check: ok (36 runtime files under -DSP_NO_SLAB -DSP_NO_GC_PHASES)
spin-e2e: ALL GREEN
```

The two `pkg.tmpdir` programs expect a read-only directory, which root can write; as another
user they pass. `proc_iterator_rebound_self` gives the same C and the same C compiler error
(`_capv_IteratorMaker_from_1` undeclared) on master 5280bfe without this branch.

Since then rebased on ee26156: one conflict in `emit_slot_nil_read`, and the table of first values
that 78e2143 added now has `SP_FLT(0.0)` and `sp_ofloat_of(SP_FLT(0.0))`. On it, 1895 corpus
programs (the 444 with Floats and a sample of the rest) give master's C but for these spellings,
and pass; optcarrot's C compiles to the same machine code as master's.

- [x] If optcarrot's generated C changed: only in these spellings; the same machine code
  (`objdump -d`), checksum unchanged

---

Held in the fork, `sp-use-float32` (one commit on `sp-float-codegen`; if posted, "Depends on: #16360"): `SP_USE_FLOAT32=1` makes
`sp_float` float. `lib/sp_types.h` switch; `lib/sp_float32_math.h` (`_Generic`, as `<tgmath.h>`);
runtime fixes (8-byte reads of a Float, `pack` D/E/G, rounding to digits, `Integer#remainder`,
shortest `to_s`); `:float_array` passed converted; `test/float32/` and `make float32-check`. Gate
green on 690612d. 330 of the 444 Float tests print what CRuby prints; the rest differ as mruby's
float32 does. newlib-test under qemu-arm passes but for `sensor_log.rb` (8.662 for 8.663).

Later, separately: `ffi_func` to a `static inline` of `ffi_source` (fails to link with GCC);
`:float_array` of a mixed Array reads Integers as 0 (to check on master); the signal poll (held).
