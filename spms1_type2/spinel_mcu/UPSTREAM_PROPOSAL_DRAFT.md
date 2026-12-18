# DRAFT: pull requests for matz/spinel (not opened)

> [!WARNING]
> **DRAFT -- NOT OPENED.** A memo. Nothing here has been posted or agreed with the Spinel project.

Two pull requests, opened together, the second on the first. Fork risgk/spinel, one commit each,
on master 690612d (2026-12-18): `sp-float-codegen` (PR 1), `sp-use-float32` (PR 2).

To open: rebase both on master, run `make gate` on each, paste its lines below, open PR 1, then
PR 2 with its number. (Run as root, two corpus programs of `pkg.tmpdir` fail: they check that a
directory is not writable. As another user they pass.)

---

## PR 1: codegen: spell Float as the runtime defines it

### What this changes

The generated C is written in `sp_float` almost everywhere already. The few places that spell
double themselves now leave it to `lib/sp_types.h`:

| Before | After | `sp_types.h` defines it as |
|---|---|---|
| `double` for a Float | `sp_float` | `double` |
| `0.5` | `SP_FLT(0.5)` | `0.5` |
| `DBL_EPSILON`, `DBL_MAX`, ... | `SP_FLT_EPSILON`, `SP_FLT_MAX`, ... (as mruby's `MRB_FLT_*`) | `DBL_EPSILON`, ... |
| `M_PI`, `M_E` | `SP_FLT_PI`, `SP_FLT_E` | `M_PI`, `M_E` |

With these definitions the C compiles to the same machine code. The C types of `ffi_func`,
`IO::Buffer` and Fiddle stay double.

Why: many boards that `lib/newlib` builds for have a single-precision FPU only (Cortex-M4F/M33,
ESP32-S3), where every double is done in software. A runtime with `sp_float` as float (the next
pull request) needs the generated C to follow it. The headers decide rather than an option of the
compiler, so the same program gives the same C; and unlike `#define double float`, what must stay
double stays double.

### `make gate` (on this branch merged with current master)

```
(paste)
```

---

## PR 2: Add SP_USE_FLOAT32: a Float as a C float, for single-precision FPUs

### What this changes

As mruby's `MRB_USE_FLOAT32`, `SP_USE_FLOAT32=1` makes `sp_float` float. The default is double
and nothing changes.

- `lib/sp_types.h`: `sp_float`, `SP_FLT()` and `SP_FLT_*` in one place.
- `lib/sp_float32_math.h`: a `<math.h>` call with a float goes to the float version, as
  `<tgmath.h>` sends it (C11 `_Generic`); with a double, to the double one.
- Fixes, each harmless with double:
  - a Float's bits read as 8 bytes (hash keys NaN and -0.0, `Array#uniq`, Range and Complex
    hashes, `Random.new(Float)`)
  - `pack` D/E/G copying the storage
  - rounding to digits scaled in double (`0.1.ceil(1)` was 0.2)
  - `Integer#remainder` comparing with a double literal that is Infinity as a float
- `Float#to_s` prints the shortest digits that read back as the same float (`0.1`).
- FFI `:float_array` stays a `const double *`: a float array is passed converted, as
  `:int_array` already is where `sp_int` is 32 bits.

Answers differ from CRuby's as with mruby's float32: fewer digits, integers past 2^24, Infinity
past `FLT_MAX`, Rational of a Float, Time's nanoseconds in a Float, the last bit of a Bignum's
`fdiv`. Of the 444 Float-related tests of `test/`, 330 still print what CRuby prints; the others
differ only in these ways.

Tests: `test/float32/*.rb` (`# spinel: not-cruby`, the float answers), run by
`make float32-check`, a new gate leg after `gate-mcu-defines`. Also checked: the default gives
the same results as master; `newlib-test` with `SP_USE_FLOAT32=1` under qemu-arm passes, but for
`sensor_log.rb`, which prints a rounded average (8.662 for CRuby's 8.663).

### `make gate` (on this branch merged with current master)

```
(paste)
```

- [x] New tests: `# spinel: not-cruby` (the float answers, not CRuby's)
- [x] Values past 2^31 are marked `# spinel: int64`
- [ ] Depends on: # (PR 1)

---

Later, separately: `ffi_func` to a `static inline` of `ffi_source` (fails to link with GCC);
`:float_array` of a mixed Array reads Integers as 0 (to check on master); the signal poll (held).

Behind this: https://github.com/risgk/midi_synthesizer_spms1 (`spms1_type2/`).
