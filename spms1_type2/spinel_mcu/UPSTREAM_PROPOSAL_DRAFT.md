# DRAFT: pull request for matz/spinel (not opened)

> [!WARNING]
> **DRAFT -- NOT OPENED.** A memo. Nothing here has been posted or agreed with the Spinel project.

One pull request: fork risgk/spinel, branch `sp-float-codegen`, one commit, on master 1dca57f
(2026-12-18). It finishes the rename of b2fbb7c09 ("Name the scalar types after spinel, not after
mruby", 2026-08-18), which meant to reach "the C the compiler emits". Whether to go on to a float
`sp_float` is left to the maintainers; `sp-use-float32` stays in the fork (below).

To open: rebase on master, run `make gate`, paste its lines below, open.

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
(Cortex-M4F/M33, ESP32-S3), where every double is done in software; there `sp_float` as float,
as mruby's `MRB_USE_FLOAT32`, would be much faster. I have a branch that does this, with the
runtime fixes it needs and a gate leg, if that is of interest.

### `make gate` (on this branch merged with current master)

```
(paste)
```

---

Held in the fork, `sp-use-float32` (one commit on `sp-float-codegen`): `SP_USE_FLOAT32=1` makes
`sp_float` float. `lib/sp_types.h` switch; `lib/sp_float32_math.h` (`_Generic`, as `<tgmath.h>`);
runtime fixes (8-byte reads of a Float, `pack` D/E/G, rounding to digits, `Integer#remainder`,
shortest `to_s`); `:float_array` passed converted; `test/float32/` and `make float32-check`. Gate
green on 690612d. 330 of the 444 Float tests print what CRuby prints; the rest differ as mruby's
float32 does. newlib-test under qemu-arm passes but for `sensor_log.rb` (8.662 for 8.663).

Later, separately: `ffi_func` to a `static inline` of `ffi_source` (fails to link with GCC);
`:float_array` of a mixed Array reads Integers as 0 (to check on master); the signal poll (held).

Behind this: https://github.com/risgk/midi_synthesizer_spms1 (`spms1_type2/`).
