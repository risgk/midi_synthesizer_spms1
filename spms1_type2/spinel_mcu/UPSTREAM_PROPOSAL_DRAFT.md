# DRAFT: issue for matz/spinel (not filed)

> [!WARNING]
> **DRAFT -- NOT FILED.** Kept here as a memo. Nothing in it has been posted or agreed with the
> Spinel project. Checked against Spinel master 9a72329 (2026-12); check it again before posting.

**Title:** Float as float, chosen by the runtime, not the compiler

## Background

I run a real-time audio program written in Ruby on an RP2350 (Raspberry Pi Pico 2) with no OS,
compiled by Spinel. Its per-sample work is Ruby; the same source runs on CRuby as the reference.

The RP2350's Cortex-M33, like the Cortex-M4F, has a single-precision FPU only. With Float as
double, every Float operation of the per-sample code is a call to the soft-float routines
(`__aeabi_dmul`, `__aeabi_dadd`, ...) in place of one FPU instruction.

## Proposal

mruby lets Float be float (`MRB_USE_FLOAT32`). For Spinel I would not ask for a compiler option:
the generated C is already written almost entirely in `sp_float`, and the few places that spell
double themselves could be spelled so that the runtime's headers decide:

| The generated C today | Instead | Defined by `lib/sp_types.h` as, by default |
|---|---|---|
| `double` in casts and temporaries | `sp_float` | `double` |
| Float literals (`0.5`) | `SP_FLT(0.5)` | `0.5` |
| `DBL_EPSILON`, `DBL_MAX`, ... (Float's constants) | `SP_FLT_EPSILON`, `SP_FLT_MAX`, ... | `DBL_EPSILON`, `DBL_MAX`, ... |
| `M_PI`, `M_E` (`Math::PI`, `Math::E`) | `SP_FLT_PI`, `SP_FLT_E` | `M_PI`, `M_E` |

The names follow mruby's `MRB_FLT_EPSILON` and the like. With the defaults the C is as it was.
A runtime for float defines them first (`typedef float sp_float`, `SP_FLT(x) x##f`, `FLT_*`).
The math functions need nothing: they are called with `sp_float` arguments already.

**Done in a fork** (risgk/spinel, branch `sp-float-codegen`, on master 9a72329): about 70
places in `src` that spell `double` for a Float, about 80 literals of its templates (`0.0`,
`1.0`), the program's literals (one place), the Float and Math constants, and the defaults in
`lib/sp_types.h`. The C types of `ffi_func`, `IO::Buffer` and Fiddle stay `double`.

- With double, my program's C compiles to the same machine code as before, and the 444
  Float-related tests of `test/` give the same results as master.
- With float, defined in `sp_types.h`, my synth core is the same machine code as what I get today
  with `#define double float` and `-fsingle-precision-constant` after the runtime. Neither is
  needed any more, and clang, which ignores that option, now gives the same result as GCC.

Only the generated-C part is proposed here: with double it changes nothing. The float runtime
(`sp_float` in the runtime's own code, the float math functions, `Float#to_s`) is a larger,
separate step that I carry in my patch; it differs from CRuby (`0.1 + 0.2` is 0.3), so it would
need its own tests.

## Smaller, separate

- **`--int-overflow=wrap` with `-c`.** The mode reaches the C only as `-DSP_INT_OVERFLOW_MODE_WRAP`
  on the command line of the C compiler `spinel` runs. With `-c`, compiled elsewhere, the C
  compiles in the default raise mode. Writing the define at the top of the C would make the file
  carry its mode.
- **An `ffi_func` to a header's static inline function.** Since 2026.10.25 an `ffi_func` is
  declared under a private name with an asm label (`sp_ffi_f30_set_bus_signal`). That is right for
  a library call, but a `static inline` function of a header read ahead of the generated code is
  no longer the function called: the link fails, and nothing is inlined. I rewrite the C back to
  the plain name. An opt-in, e.g. `ffi_func ..., inline: true`, would make that unneeded.
- **The signal poll at every loop.** Each loop's back edge reads `sp_sig_pending_flag`, which is
  volatile, also under `SP_NO_SIGNALS`. On a microcontroller it held GCC back from optimizing the
  per-sample loop (12% slower, emulated, 2026.10.25). I define the flag as a constant 0 after the runtime.
  Under `SP_NO_SIGNALS` the poll could be left out.
- **`#line` names Spinel's own files by the full path** (`/home/me/spinel/builtins/comparable.rb`),
  so the C differs from one machine to the next. I keep the C in the repository and check it in
  CI, so I rewrite these to `builtins/comparable.rb`.

For bare metal itself, `lib/newlib` on master now covers most of what I patched (no POSIX, no
signals, no slab). I have not moved to it yet; my build is the Arduino IDE, which passes no `-I`,
`-include` or `-D`. I will report what remains after trying it.

I would be glad to send pull requests for any of these.

The program: https://github.com/risgk/midi_synthesizer_spms1 (`spms1_type2/`).
