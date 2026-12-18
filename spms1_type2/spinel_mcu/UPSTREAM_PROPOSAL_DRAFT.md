# DRAFT: pull requests for matz/spinel (not opened)

> [!WARNING]
> **DRAFT -- NOT OPENED.** Kept here as a memo. Nothing in it has been posted or agreed with the
> Spinel project. Checked against Spinel master 9a72329 (2026-12); check it again before opening.

Two pull requests, opened together, the second depending on the first (Spinel's CONTRIBUTING.md:
no issue first, small branches, `make gate` pasted, the why rather than the history). The work is
in the fork risgk/spinel: `sp-float-codegen` (the first) and `sp-use-float32` (the second, one
commit on top of the first; `sp-float-runtime` was the experiment it was redone from).

To do before opening:

- [x] redone for upstream as `sp-use-float32` (no stand-ins for SPMS-1's headers; `SP_USE_FLOAT32`)
- [x] the float tests (`test/float32/`, `# spinel: not-cruby`) and `make float32-check`
- [ ] `make gate` on both, one after the other on the same master commit, just before opening
  (PR 1 gated once, below, to see that it can be)

No measurement is needed for the why: that double is done in software on these cores is known,
and mruby's `MRB_USE_FLOAT32` is the precedent. One line of what SPMS-1 saw is enough.

## PR 1: Spell Float in the generated C as the runtime defines it

**What this changes**

The generated C is written almost entirely in `sp_float` already. The few places that spell
double themselves are now spelled so that the runtime's headers decide:

| The generated C before | After | Defined by `lib/sp_types.h` as |
|---|---|---|
| `double` in casts and temporaries | `sp_float` | `double` |
| Float literals (`0.5`) | `SP_FLT(0.5)` | `0.5` |
| `DBL_EPSILON`, `DBL_MAX`, ... (Float's constants) | `SP_FLT_EPSILON`, `SP_FLT_MAX`, ... | `DBL_EPSILON`, `DBL_MAX`, ... |
| `M_PI`, `M_E` (`Math::PI`, `Math::E`) | `SP_FLT_PI`, `SP_FLT_E` | `M_PI`, `M_E` |

In `src`: about 70 places that spell `double` for a Float, about 80 literals of the templates
(`0.0`, `1.0`), the program's literals (one place), and the Float and Math constants. The C types
of `ffi_func`, `IO::Buffer` and Fiddle stay `double`, as do Time's nanoseconds. With the
defaults the C compiles as before.

**Why**

Many boards that `lib/newlib` builds for have a single-precision FPU only (Cortex-M4F, Cortex-M33,
ESP32) or none. There, every Float operation in double is a call to the soft-float routines. A
runtime that defines `sp_float` as float (PR 2) needs the generated C to follow it.

**Chosen and rejected**

- Chosen: the runtime's headers decide, when the C is compiled. The compiler emits the same C
  whatever Float is to be, and has no option for it.
- Rejected: an option of the compiler. It would emit different C for the same program.
- Rejected: `#define double float` around the runtime and the generated C, as users do now. It
  also changes what must stay double, and declarations and definitions can disagree unnoticed
  (in the one program I know that does it, `Float#to_s` printed garbage until an LTO type check).
- The names follow mruby's `MRB_FLT_EPSILON` and the like.

**Tests**

- The Float-related tests of `test/` (444) give the same results as master.
- A program's C compiles to the same machine code as before (checked with
  arm-none-eabi-gcc for a Cortex-M33).
- `make gate`, merged with master c6b1094 (2026-12-18): every leg green but two programs of the
  corpus, `pkg.tmpdir.tmpdir_env_order` and `tmpdir_expand_usable`, which check that a directory
  is not writable and fail when run as root, as here. It found one thing: the GC root elision
  read `SP_FLT(` as a call it does not know, and a method that cannot collect kept its GC frame;
  `SP_FLT` is now in its list of calls that stay inside the runtime.

## PR 2: Float as float, opt-in (depends on PR 1)

**What this changes**

`SP_USE_FLOAT32` (as mruby's `MRB_USE_FLOAT32`; 0 by default) makes `sp_float` float. Under it:

- the runtime written in `sp_float` where it means a Float; `double` kept where it means double
  (`sp_dtoa`, the GC's clocks, `Time`)
- the Float constants as `FLT_*`, the literals as float constants (`SP_FLT(x)` as `x##f`)
- the math functions sent to their float versions (`sinf`, `floorf`) by `lib/sp_float32_math.h`,
  which `spinel_rt.h` includes after `<math.h>`. It also reaches the C of an `ffi_source`, which
  follows `spinel_rt.h`; docs/FFI.md says so, and that `(sqrt)(x)` calls the double one there
  (`ffi_func` declarations use asm labels and are not touched)
- `Float#to_s` giving the shortest digits that read back as the same float (`0.1`,
  `0.33333334`); `String#to_f` reads a double and converts it

Without it nothing changes.

**Fixed on the way** (each harmless with double, wrong with float)

- a Float's bits copied as 8 bytes from a 4-byte float: the hash of a Float key, of a Float
  Range end and of a Complex part, the identity hash, the Float set of `Array#uniq`, `&` and `-`,
  `Random.new(Float)` (NaN and -0.0 keys were not found). Found with `-Warray-bounds=2`.
- `pack` D, E and G over a Float Array copied its storage as doubles
- `Float#round`, `floor` and `ceil` with digits scaled in double (`0.1.ceil(1)` was 0.2), and the
  digit counts taken from `DBL_DIG`
- `Integer#remainder` (builtins/integer.rb) compared with `1.7976931348623157e+308`, which is
  Infinity as a float; now `Float::MAX`
- an FFI `:float_array` handed C the array's storage, float elements where C expects double. It
  stays a `const double *`: a float array is copied converted, as `:int_array` already is where
  `sp_int` is 32 bits.

**Answers that differ from CRuby**

As with mruby's `MRB_USE_FLOAT32`: fewer digits (`0.1 + 0.2` is 0.3), integers past 2^24 lose
precision, past `FLT_MAX` is Infinity (`1.0e39`), Rational of a Float has a denominator of 2^27 or
so, Time keeps no nanoseconds in a Float, and `Integer#fdiv` of a Bignum, which relies on double's 53
bits to round once, may round the last bit of a float twice. With `SP_USE_FLOAT32` on, 330 of the 444 Float-related
tests print what CRuby prints; the 105 others (and the 9 that fail on master too) differ in these
ways only, checked one by one.

**Tests**

The CRuby comparison does not apply, so the float mode has its own: `test/float32/*.rb`, marked
`# spinel: not-cruby`, with what the float mode answers (basics, `to_s`, NaN and -0.0 keys,
`uniq`, `pack`, rounding to digits, `remainder`, an FFI `:float_array`). `make float32-check`
(`tools/float32_check.sh`, after `mcu_defines_check.sh`) compiles every runtime file with
`SP_USE_FLOAT32=1`, links each program against them and compares; it is also a gate leg,
`gate-float32`. The 444 Float-related tests: with the default 435 pass as on master; with
`SP_USE_FLOAT32` 330 print what CRuby prints, as above.

## Later, separate

- **An `ffi_func` to a function `ffi_source` defines static inline** (independent of the two
  above). With GCC the call goes to the asm-labeled private name and the link fails, with LTO too;
  a plain function there is not inlined without LTO. clang inlines both. Reproduced with the
  example of docs/FFI.md. Not implemented yet.
- **The signal poll at every loop**, held: `sp_sig_pending_flag` also asks a safe point for a
  collection (#11106), so it cannot go with `SP_NO_SIGNALS`. Without signals and threads it might
  not need to be volatile; measure on master first.
- **An FFI `:float_array` of a mixed Array** (`[0.1, 2]`): the Integer elements are read as 0
  (`sp_PolyArray_ffi_float_data` reads `.v.f` of each). Not about float; on master too, to check.
- Not proposed: the int-overflow mode with `-c` (`--print-build` carries it), `#line` with full
  paths (`--no-line-map`), bare metal (`lib/newlib` covers most of it; SPMS-1 is to try it).

The program behind this: https://github.com/risgk/midi_synthesizer_spms1 (`spms1_type2/`).
