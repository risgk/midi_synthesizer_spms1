# Pull request for matz/spinel: #16360, merged

> [!NOTE]
> **MERGED** 2026-12-18 19:00 UTC by Matz (8e8000b, "Merge PR #16360"); opened as
> https://github.com/matz/spinel/pull/16360 (the body below as posted).
> PR 2 (`sp-use-float32`, SP_USE_FLOAT32) was posted as matz/spinel#16475 and **MERGED**
> 2026-12-19 (head aabc4f5, in master 7c3dca5); the branch spinel-master takes it (spinel-sp-float merged in).

One pull request: fork risgk/spinel, branch `sp-float-codegen`, one commit, on master ee26156
(2026-12-18). It finishes the rename of b2fbb7c09 ("Name the scalar types after spinel, not after
mruby", 2026-08-18), which meant to reach "the C the compiler emits". Whether to go on to a float
`sp_float` is left to the maintainers; `sp-use-float32` stays in the fork (below).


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

# PR 2: SP_USE_FLOAT32, matz/spinel#16475, merged (2026-12-19)

Fork risgk/spinel, branch `sp-use-float32` (861edb4), one commit on master b366124 (#16360 is in
master; `sp-float-codegen` is deleted). Gate on ce7ce5b (a287714); rebased on 793f9ca with one
conflict (`sp_poly_join_timeout` became `SP_O0_INLINE`), then build, `float32-check`, the 444
tests both ways and newlib-test again: the same results (2026-12-19). Then `float32-check` taken
out of the gate (2168ef5: Makefile and the commit message only). Then `Integer#remainder` left as
master has it (9ac6bf3; docs/newlib.md says what it answers under the switch); machine code
compared again on 793f9ca, the 444 float count again: as below. Rebased on b366124 (861edb4, no
conflict); `make -k gate` on it (04:38-07:03 UTC): the block below. Before opening: rebase on
the master of the day; if it moved, a short re-check.

## Add SP_USE_FLOAT32: a Float as a C float, for single-precision FPUs

### What this changes

Since #16360 the generated C spells a Float the way `lib/sp_types.h` defines it. This adds the
other half, a switch of the build: `-DSP_USE_FLOAT32=1` makes `sp_float` a C float, as mruby's
`MRB_USE_FLOAT32` does. It is for a board whose FPU has single precision only (Cortex-M4F, M33,
ESP32-S3), where every double is done in software. The default stays double.

As with `--int-overflow=wrap` and `SP_NO_SIGNALS`, the one who builds chooses to answer
otherwise than CRuby: the answers are then the float's. `docs/newlib.md` says so, and what
differs.

- `lib/sp_types.h`: `sp_float`, `SP_FLT()` and `SP_FLT_*` for float, in the same block as for
  double.
- `lib/sp_float32_math.h`: a `<math.h>` call with a float goes to the float version, as
  `<tgmath.h>` sends it (C11 `_Generic`, as `SP_BI_BOX` uses); with a double, to the double one.
  Empty without the switch.
- The runtime follows `sp_float` where it took a double, e.g. `sp_flo_divmod` (as CodeRabbit
  noted on #16360).
- Fixes for a float, each the same code with double:
  - a Float's bits read as 8 bytes (hash keys, `Array#uniq`, Range and Complex hashes,
    `Random.new(Float)`): `SP_FLT_BITS`, the `memcpy` it was with double
  - `pack` D/E/G copying the storage
  - rounding to digits scaled in double (`0.1.ceil(1)` was 0.2)
- `Float#to_s` prints the shortest digits that read back as the same float (`0.1`).
- FFI `:float_array` stays a `const double *`: a float array is passed converted, as
  `:int_array` already is where `sp_int` is 32 bits.

### With double (the default)

Nothing changes. Compared on x86-64 with GCC `-O2`, against master:

- the runtime: the same machine code in 35 of 36 objects; in `sp_poly_cold.o` GCC allocates
  registers otherwise in two functions, as it does on master alone when its `double` is spelled
  `sp_float`
- the 444 Float-related tests of `test/`: the same machine code in 438; 5 differ only so, by the
  spelling (with `sp_float` spelled `double` they are the same), and 1 does not compile on
  either
- optcarrot: the same C and machine code

### With SP_USE_FLOAT32

Answers differ from CRuby's as with mruby's float32: about 7 digits, integers past 2^24, Infinity
past `FLT_MAX`, Rational of a Float, Time's nanoseconds in a Float, the last bit of a Bignum's
`fdiv`, and `Integer#remainder` by an infinite Float of the other sign, NaN for the receiver.
Of the 444 Float-related tests of `test/`, the 432 that build without a flag of their own were
run so: 327 still print what CRuby prints; the others differ only in these ways.

`Integer#remainder` is left as it is: `builtins/integer.rb` compares with the literal
`1.7976931348623157e+308`, Infinity as a float. Comparing with `Float::MAX` answers right, but
`-Float::MAX` roots `r` once on that path with double too, and the default should not change
for this. So under the switch GCC also warns of that literal (`-Woverflow`, "floating constant
exceeds range of 'float'") where a program calls `Integer#remainder`, `make float32-check`
included.

Tests: `test/float32/*.rb` (`# spinel: not-cruby`, the float answers), run by
`make float32-check` (ok). The float build is not in the gate: `make float32-check` runs it, as
`newlib-test` runs the newlib build.

`newlib-test` with `SP_USE_FLOAT32=1` under qemu-arm passes, but for `sensor_log.rb`, which
prints a rounded average (8.662 for CRuby's 8.663).

### `make gate` (on this branch merged with current master)

On master b366124, run as root:

```
Tests: 16864 pass, 2 fail, 0 error
FAIL: pkg.tmpdir.tmpdir_env_order
FAIL: pkg.tmpdir.tmpdir_expand_usable
Benchmarks: 75 pass, 0 fail, 0 error, 0 skip
checksum: 59662
Optcarrot: OK
Rubyboy: OK
rubyspec-gate[core/hash]: 1 regression(s):
each_pair_spec__008	FAIL	MSPEC-DONE pass=2 fail=2
rubyspec-gate: the other 21 suites, all expected-PASS examples still pass
pkg-ondemand-test: 48 pass (rexml psych yaml date getoptlong observer)
compile-time-test: pass
method-table-check: pass (17064 programs, 1 did not compile; ...)
mcu-defines-check: ok (36 runtime files under -DSP_NO_SLAB -DSP_NO_GC_PHASES)
spin-e2e: ALL GREEN
```

The two `pkg.tmpdir` programs expect a read-only directory, which root can write.
`each_pair_spec__008` fails the same on master b366124 without this branch.

- [x] New tests: `# spinel: not-cruby` (the float answers, not CRuby's)
- [x] Values past 2^31 are marked `# spinel: int64`

---

Later, separately: `ffi_func` to a `static inline` of `ffi_source` (fails to link with GCC);
`:float_array` of a mixed Array reads Integers as 0 (to check on master); the signal poll (held).
Seen on master (793f9ca), not reported, and fixed by master since: `map` on a Hash subclass
skipped its own `each` (rubyspec `each_pair_spec__008` passes on 7c3dca5, 2026-12-19). (`newlib-test` stopping at
`lib/sp_net.c`'s `IFF_*`, since 7917d82, is fixed on master by 62a892c.)

---

# PR 3 (draft): newlib's `_POSIX_TIMERS` 0 -- **not to be opened** (2026-12-20)

> [!NOTE]
> Held back: in POSIX, `_POSIX_TIMERS` 0 means the functions are there, to be checked with
> `sysconf(_SC_TIMERS)` at run time. Arduino-Pico's toolchain declares them with 0 and nothing
> defines them (neither its libc nor the core's 19 archives), so the gap is the toolchain's, and
> Spinel's `#ifndef _POSIX_TIMERS` follows POSIX there. SPMS-1 keeps its own weak `clock_gettime` in
> `sp_newlib.c` (spinel_mcu.patch). The branch stays in the fork; the draft is kept for reference.

Fork risgk/spinel, branch `newlib-posix-timers-0`, one commit (965981a), on master acade68
(2026-12-20). Two files: `lib/newlib/time.h`, `docs/newlib.md`.

The body to paste:

---

## newlib: clock_gettime and the rest where _POSIX_TIMERS is 0

### What this changes

Some newlib toolchains define `_POSIX_TIMERS` as 0 in `<sys/features.h>`: Arduino-Pico's
(earlephilhower/pico-quick-toolchain, `lib-posix-timers.patch`, newlib 4.6) does. Its `<time.h>` then
declares `clock_gettime`, `clock_getres` and `nanosleep`, and its C library defines none of them.

`lib/newlib/time.h` gives its inline ones only under `#ifndef _POSIX_TIMERS`, so there it gives
none, and every program fails to link (`sp_gc.c` reaches `clock_gettime`). It now gives them where
`_POSIX_TIMERS` is 0 as well, under names of their own (`#define clock_gettime
sp_newlib_clock_gettime`), as an inline function may not follow the extern declaration. A
`_POSIX_TIMERS` above 0 is left alone. They still need no archive, as `docs/newlib.md` says (updated).

### Tests

- `make newlib-test NEWLIB_ARCH="-mcpu=cortex-a9 -marm -D_POSIX_TIMERS=0"` (Debian's
  arm-none-eabi, newlib 4.4, which leaves `_POSIX_TIMERS` undefined, made to declare them):
  `undefined reference to 'clock_gettime'` on master; all 4 pass with this, including the link
  without `libspinel_newlib.a`
- `make newlib-test`: all 4 pass, as on master
- Arduino-Pico's arm-none-eabi-gcc (pqt-gcc 5.0.0, `-mcpu=cortex-m33 -mthumb`): a program calling
  the three through `-I lib/newlib` leaves them undefined on master, and links them with this

---

## 日本語訳 (paste しない)

### newlib: _POSIX_TIMERS が 0 のときの clock_gettime など

#### 変更内容

`<sys/features.h>` で `_POSIX_TIMERS` を 0 と定義する newlib ツールチェーンがあります: Arduino-Pico のもの
(earlephilhower/pico-quick-toolchain の `lib-posix-timers.patch`、newlib 4.6) がそうです。そこでは `<time.h>` が
`clock_gettime`、`clock_getres`、`nanosleep` を宣言しますが、C ライブラリはどれも定義していません。

`lib/newlib/time.h` はインライン版を `#ifndef _POSIX_TIMERS` のときだけ出すので、そこでは何も出さず、どの
プログラムもリンクに失敗します (`sp_gc.c` が `clock_gettime` を呼びます)。この変更で `_POSIX_TIMERS` が 0 の
ときも、別名 (`#define clock_gettime sp_newlib_clock_gettime`) で出すようにしました。extern 宣言の後に同名の
インライン関数は置けないためです。`_POSIX_TIMERS` が 0 より大きい場合はそのままです。これまでどおり
アーカイブは不要で、`docs/newlib.md` も更新しました。

#### テスト

- `make newlib-test NEWLIB_ARCH="-mcpu=cortex-a9 -marm -D_POSIX_TIMERS=0"` (Debian の arm-none-eabi、
  newlib 4.4。`_POSIX_TIMERS` は未定義なので、宣言させるために指定): master では
  `undefined reference to 'clock_gettime'`、この変更で 4 つとも pass (`libspinel_newlib.a` なしのリンクも含む)
- `make newlib-test`: master と同じく 4 つとも pass
- Arduino-Pico の arm-none-eabi-gcc (pqt-gcc 5.0.0、`-mcpu=cortex-m33 -mthumb`): 3 つを `-I lib/newlib` 経由で
  呼ぶプログラムが、master では未定義、この変更でリンクできる

---


---

# PR 4 (draft, not opened): `ffi_func ..., inline: true`

Fork risgk/spinel, branch `ffi-inline`, one commit (df07f4b), on master acade68 (2026-12-20). Files:
`src/compiler.h`, `src/analyze_scope.c`, `src/codegen.c`, `src/codegen_util.c` (16 lines), `docs/FFI.md`,
`test/ffi_func_inline.rb`. With it, SPMS-1 could drop the first half of `after_spinel.sh` (its
`spms1_main.c` then differs only by the externs it no longer has and `:inline` in the symbol table).

The body to paste:

---

## ffi_func inline: true: call the function as the C in scope declares it

### What this changes

An `ffi_func`'s extern takes a private name bound to the symbol by an asm label. That keeps it
clear of a header's own prototype, but it leaves a `static inline` function out of reach: there is
no symbol to bind to, and the link fails.

```ruby
module Tiny
  ffi_source <<~C
    static inline intptr_t tiny_double(intptr_t n) { return n * 2; }
  C
  ffi_func :tiny_double, [:long], :long
end
puts Tiny.tiny_double(21)   # undefined reference to `tiny_double'
```

Such functions are common where FFI is used for hardware: an SDK's GPIO and register accessors
(the Raspberry Pi Pico SDK's `gpio_put`, for one) are `static inline` in its headers, and small
helpers in an `ffi_source` fragment are best inlined into the loop that calls them.

A trailing `inline: true`, like `offload: true`, is Spinel's own: no extern is declared, and the
call names the function as the C in scope declares it (an `ffi_source` fragment or a header it
includes). It links, and the C compiler can inline it. Arguments and the return are converted as C
converts them in a call; a function nothing declares is a build error
(`-Werror=implicit-function-declaration`); an `ffi_struct` passed by value is refused. Without the
keyword nothing changes: the C emitted is byte for byte the same.

### Tests

- `test/ffi_func_inline.rb`: two `static inline` functions of an `ffi_source` fragment and `abs`
  from `<stdlib.h>`, with `inline: true`
- The `test/ffi_*.rb` tests: the same results as on master

---

## 日本語訳 (paste しない)

### ffi_func inline: true: C 側の宣言どおりに関数を呼ぶ

#### 変更内容

`ffi_func` の extern は、asm ラベルでシンボルに結び付けた別名で宣言されます。ヘッダー側のプロトタイプと
ぶつからないための仕組みですが、そのせいで `static inline` 関数は呼べません: 結び付けるシンボルがなく、
リンクに失敗します (上の例)。

こうした関数は、FFI をハードウェアに使う場面でよくあります: SDK の GPIO やレジスタのアクセサ
(Raspberry Pi Pico SDK の `gpio_put` など) はヘッダーの `static inline` 関数で、`ffi_source` の小さな
補助関数も、呼び出すループにインライン展開されるのが望ましいものです。

`offload: true` と同じく Spinel 独自のキーワード `inline: true` を末尾に付けると、extern を宣言せず、
C 側 (`ffi_source` の断片か、それが読み込むヘッダー) の宣言どおりの名前で呼びます。リンクでき、
C コンパイラがインライン展開できます。引数と戻り値は C の関数呼び出しと同じく変換されます。どこにも
宣言がない関数はビルドエラーになり (`-Werror=implicit-function-declaration`)、`ffi_struct` の値渡しは
拒否します。キーワードを付けなければ何も変わらず、生成される C はバイト単位で同じです。

#### テスト

- `test/ffi_func_inline.rb`: `ffi_source` の `static inline` 関数 2 つと `<stdlib.h>` の `abs` を `inline: true` で
- `test/ffi_*.rb`: master と同じ結果

---

# Candidate (held, no draft yet): Float#to_i's range test on the bits

Fork risgk/spinel, branch `float-to-i-bits` (a5d8278, on acade68): `sp_float_to_i_checked` tests
|f| < 2^(N-1) as one unsigned compare of the bits, lets -2^(N-1) through, and calls
`sp_float_to_i_raise` (SP_NORETURN) only to raise. The same answers as master (every float bit
pattern, 20 million double ones; the to_i tests and the promote ones). Measured: on the RP2350 the
synth's load 1384 us against 1426 us with master's test (1375 unchecked); on x86 (Xeon, shared VM)
a to_i loop 24.6% faster, a wavetable loop 11.4% faster, bm_ao_render the same. Not measured on
aarch64. SPMS-1 takes it in spinel_mcu.patch (9a0ccf4).
With the slow typed-Array read declared pure (next), the numbers are 1358 us against 1413 us with
master's test (1337 unchecked).

# Candidate (held, no draft yet): the slow typed-Array read declared pure

69e47b261b ("Evict out-of-line and GC-callback statics from runtime headers", 2026-12-04) moved
`sp_IntArray_oget_slow` and `sp_FloatArray_oget_slow` from `static` in lib/sp_array.h to
lib/sp_array.c. A call gcc cannot see into may write any memory, so the typed reads around it
(`a[i]` as an sp_ofloat / sp_oint) reload, or store first, what they hold in registers. The
function only reads the array and returns (no store, no allocation, no raise), so
`__attribute__((pure))` on the two declarations is exact. On the RP2350 (sim_load, the same .rb):
1364 us -> 1326 us with the other two causes taken out (2026.11.29: 1321 us); in the synth as it
is, 1384 us -> 1358 us. More vldr / ldr.w / str.w, and a frame 40 bytes larger, before it. Not
measured on x86 yet (wanted for a PR: a loop of typed-Array reads beside stores to ivars).
SPMS-1 takes it in spinel_mcu.patch (84952d5). A PR would add an SP_PURE beside SP_COLD in
lib/sp_compat.h.

# Candidate (held, no draft yet): `recv[i] = v`'s receiver held and rooted when nothing needs it

lib codegen_stmt.c, the typed Array `[]=` arm: `ti` (and with it a temp for the receiver,
rooted in a `_gcf.v` slot set before and cleared after the set) is taken whenever
`op_order_of(c, id) != NULL`, i.e. whenever the operand-order record (order_plan.c, #11506) has a
row for the call. A row is made as soon as the value runs code and an operand before it is not a
scalar (rule 1's order_immutable takes only scalar variables), even when that operand's slot is
OPA_INLINE: `audio_buffer_l[i] = signals[slot] * gain`, with `signals` an object whose `[]` is
the program's, holds and roots `audio_buffer_l`, a local nothing in the value can rebind. About
13 instructions a store; on the RP2350 2 stores a sample, about 11 us a buffer (1384 -> 1373).
A fix would ask the receiver's and the index's slots (op_slot_of: HOLD or AHEAD) rather than the
row's existence, and root the receiver's temp only when the index or the value may allocate.
Not drafted; the gate's coverage of operand order (#11506's tests) would be what to run.
