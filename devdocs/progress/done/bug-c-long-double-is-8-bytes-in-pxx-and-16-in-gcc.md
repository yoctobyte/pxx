---
track: C
prio: 65
type: bug
status: done
found: 2026-09-01
found-by: frankC
owner: claude-pxx
summary: "C `long double` is mapped to double (clexer.inc:342), so it is 8 bytes where gcc's is 16. MEASURED both sides: `struct { long double x; }` is sizeof 16 under gcc and 8 under pxx. Any such struct crossing a real C boundary therefore disagrees about its own SIZE before any calling-convention question is reached, and psABI puts an x87 member in MEMORY class where pxx would see one SSE eightbyte. Found by writing the NEGATIVE control for the new SysV classifier: the classifier's tyExtended refusal is unreachable from C because the frontend erases the distinction first, so a guard that looks like it covers long double cannot fire. Pre-existing and independent of the aggregate-classification work."
---

# `long double` is 8 bytes in pxx and 16 in gcc

`clexer.inc:342` says it plainly — *"l/L is long double, which we map to
double"*. That is a reasonable simplification for arithmetic and it is not one
for an ABI.

## Measured, both sides

```
gcc: sizeof(long double)=16   sizeof(struct { long double x; })=16
pxx:                          sizeof(struct { long double x; })=8
```

The disagreement is about the TYPE's size, so it precedes every
calling-convention question. A pxx callee reading a `long double` argument laid
down by gcc reads half of it; a struct containing one has the wrong size, the
wrong field offsets after it, and the wrong class (psABI puts an x87 member in
MEMORY; pxx sees a single SSE eightbyte).

## How it was found, because the method is the reusable part

Writing the NEGATIVE control for the new SysV classifier
(`ABISysVRecordEightbytes`, `abi.inc`) — the shapes it must REFUSE rather than
guess at. The refusal is keyed on `tyExtended`, and it never fired: the C
frontend has already turned `long double` into a double, so the oracle is asked
about an 8-byte SSE field and answers confidently.

**A guard that cannot fire, in code written the same hour, found only because
the control was written.** The guard is kept — it is correct the moment a
frontend produces `tyExtended`, and the Pascal frontend has that type — but its
comment claimed a coverage it does not have, and that is what was fixed.

## Scope

Narrow: C code using `long double` across a pxx/gcc boundary. tcc's float
constant parsing is the known real user (see
`done/bug-c-crtl-long-double-math.md`, a different problem — that one was the
missing `ldexpl` family, this is the type's width).

Not proposed here: implementing x87 80-bit. The cheap honest option is to
REFUSE `long double` in a by-value aggregate parameter rather than silently
disagree, which is a diagnostic and not a feature.

## RELEASE-RISK: SILENT-WRONG

The program compiles, runs, and is WRONG with no diagnostic — so a user cannot
discover it from a message and cannot work around what they cannot see. Marked
2026-09-06 for the beta 0.1 release sweep; a beta may ship known REFUSALS, but
an unenumerated silent-wrong is the class it must not ship.

Re-measured 2026-09-06: `sizeof(long double)` and `sizeof(struct { long double x; })` are both 16 under gcc and both 8 under pxx, from the same source, both compiling and running silently. An aggregate carrying one disagrees about its own SIZE across any real C boundary before any calling-convention question is reached.

## Seen in sqlite 3.46.0 (Nodisx sqlite recipe, 2026-11-26, pxx2)

sqlite probes at start-up whether long double has more precision than
double (`hasHighPrecisionDouble`, sqlite3.c:179931). Under pxx it has not, so
`sqlite3Config.bUseLongDouble` is 0 and reals are formatted and parsed with
the double-double path. Against a stock gcc build the only difference the
recipe's 6 SQL scripts found is past 17 significant digits:
`printf('%!.20g', 0.1)` is `0.1000000000000000055` under pxx (the exact
digits) and `0.100000000000000005` under gcc's x87 path. With
`-DLONGDOUBLE_TYPE=double` on the gcc side the two builds are identical.
`tools/nodisx/sqlite/test.sh` builds its reference that way.

**Owner, 2026-11-27 — DECIDED: C `long double` must be 16 bytes, like gcc.**
"the C long double type should be 16 byte, like gcc does. this may be relevant
for other code as well." This supersedes "Not proposed here: implementing x87
80-bit" above. On x86-64 that means the psABI type: an 80-bit x87 value in a
16-byte, 16-aligned slot; class X87/X87UP (passed in memory, returned in
st(0)). crtl also needs printf/scanf %Lf/%Lg and the *l math family at that
width. Starting point: the Pascal frontend's tyExtended already loads and
stores 10-byte x87 values (ir.inc:11301), but its arithmetic narrows to
double. Other targets follow their own psABI (aarch64/riscv64: IEEE binary128,
16 bytes, soft-float). Prio raised. Queued after dhcpcd privsep (claude-dupwt).

## Re-measured 2026-12-03 (claude-dupwt, master c8c7c8cf75) — and the plan

| | gcc x86-64 | pxx x86-64 | gcc -m32 | pxx i386 |
| --- | --- | --- | --- | --- |
| sizeof / _Alignof(long double) | 16 / 16 | 8 / 8 | 12 / 4 | 8 / 8 |
| `struct { char; long double; int; }` size, offsets | 48, 16, 32 | 24, 8, 16 | 20, 4, 16 | 16, 4, 12 |
| `(1.0L/3.0L)` to 18 places | ...333333 | ...333315 | ...333333 | ...333315 |
| LDBL_MANT_DIG | 64 | 53 | 64 | 53 |

(The i386 row is internally inconsistent too: _Alignof says 8, the struct
lays it out at 4.)

**The x87 storage path is not a head start.** Pascal `Extended` reads as
`tyExtended` and symtab says 10 bytes, but a record holding one is 24 bytes
and an `array[0..2] of Extended` is 24 — the frontend narrows it to Double
before layout, so the `fldt`/`fstpt` load arms in symtab.inc are practically
dead code. Long double is a new value type end to end.

Per-target psABI, which the type must follow (owner: "like gcc does"):
x86-64 x87 80-bit in 16/16; i386 x87 80-bit in 12/4; aarch64, riscv32/64,
wasm32 IEEE binary128 16/16 (soft-float); arm32 (AAPCS) and xtensa: long
double IS double, 8/8 — those two are already right.

### Stages (each one lands on its own with gcc-checked tests)

1. **Type and storage (x86-64, i386).** `long double` becomes its own C type
   with gcc's size/alignment, struct/array/sizeof/offsetof layout, values
   stored as real x87 80-bit bit patterns: loads `fldt` and narrow, stores
   widen and `fstpt`. Literals `1.0L` encoded at 80 bits. Conversions to and
   from int/float/double. ABI: X87 class — parameters in memory, results in
   st(0); varargs on the stack, 16-aligned. crtl printf `%Lf/%Le/%Lg` and
   strtold read/write the 80-bit format. After this, every struct and call
   agrees with gcc objects bit for bit; arithmetic is still double-precision,
   so LDBL_MANT_DIG stays 53 rather than claim 64 — the remaining gap is
   precision only, and float.h says so.
2. **80-bit arithmetic.** + - * / compare, negation, conversions done on the
   x87 stack so results match gcc's digits; LDBL_* to the x87 values; printf
   and strtold at full precision; the *l math family at width.
3. **binary128 targets** (aarch64, riscv, wasm32): 16/16 layout first
   (soft-float storage via libgcc-style helpers), then arithmetic.

Pascal `Extended` (float/feature-a-extended-is-an-alias-for-double) can ride
on stage 1-2's IR support later; it has FPC's own layout (10-byte stride,
16-aligned record field), so it is a separate front-end change.

## Stage 1 done for x86-64 — 2026-12-03

`long double` is `tyExtended` on x86-64: sizeof/_Alignof 16/16, gcc's struct,
union and array layout, and the x87 80-bit pattern in memory. Values still
travel as doubles; memory boundaries convert (`fldt`/`fstpt`):

- IR_LOAD_MEM / IR_STORE_MEM (fields, elements, pointees); locals and globals
  already went through symtab's dormant Extended arms, which now get used.
- ABI: an argument is class X87 -> MEMORY, two 16-aligned stack eightbytes
  (ABISysVArgPlace, SysVMemArgAlign16, `slotExt` in both C call arms); a
  result comes back in st(0) (callee `fldt` of Result, caller
  EmitX87PopSt0ToRax). Variadic tails too; va_arg reads the overflow area
  16-aligned (`__pxx_va_arg_ld`).
- `1.5L` is typed long double; casts between float kinds are real
  conversions (a retag kept the operand's kind, so `(double)ld` and
  `(long double)d` went to the wrong variadic bank).
- crtl: printf %L reads a long double, scanf %L stores one, strtold and
  ldexpl return one (glibc's ABI under --system-libs).

Tests: c_long_double_x87_storage (layout, bytes, casts, crtl, against gcc)
and c_long_double_mixed_link (pxx object + gcc main, both call directions,
struct by value/pointer/result, many args, va_arg) in test-core.

Not yet: **i386** stays double — its backend has no 80-bit memory paths, and
turning the type on there broke every probe, so the frontend maps tyExtended
on x86-64 only. **Precision** (stage 2): arithmetic is double's, so
LDBL_MANT_DIG stays 53 and `1.0L/3` prints ...315 at 18 places where gcc
prints ...333. **binary128** targets (stage 3).

## Stage 1 done for i386 — 2026-12-03

`long double` is `tyExtended` on i386 too: sizeof/_Alignof 12/4 as gcc -m32,
x87 80-bit bytes in memory, values in xmm0 as doubles converted through st(0)
at memory boundaries (ir_codegen386.inc: symbol, field/element/pointee loads
and stores). Arguments take a 12-byte slot on both conventions: cdecl (the
C-ABI call site, `fstp tbyte [esp+off]`) and pxx's internal one (a new
`A32_EXT80` class in Arg32Class, three words, for the direct, indirect and
virtual ladders); both callee spills copy three dwords. A cdecl result comes
back in st(0) (`fld tbyte` of Result); the internal convention returns double
bits in eax:edx as for a double. va_arg goes through `__pxx_va_arg_cross32`
with size 12. crtl's %L, strtold and ldexpl needed nothing more.

Test: c_long_double_x87_storage under --target=i386 against gcc -m32's
output (c_long_double_x87_storage_i386.expected). The pxx-only build of the
mixed-link source also matches on i386.

Not yet on i386: a pxx object returning a STRUCT to gcc -m32 code crashes,
with or without a long double in it (pxx takes the hidden result pointer in
ecx, gcc -m32 pushes it as a hidden first argument and the callee pops it
with `ret $4`). That was a separate i386 ABI bug,
bug-c-i386-a-struct-result-uses-ecx-where-gcc-m32-passes-a-hidden-stack-pointer,
fixed in the next commit together with the i386 mixed-link row (c_ldml386).

Remaining: stage 2 (80-bit precision) and stage 3 (binary128 targets).

## Stage 3 layout done for aarch64 — 2026-12-04

`long double` is `tyExtended` on aarch64: IEEE binary128, sizeof/_Alignof
16/16, the layout clang --target=aarch64-linux-gnu gives every struct, union
and array (one gate, `CLongDoubleIsExt` in cparser.inc, for the type and the
`L` suffix). Values still travel as double bits in a general register, so
every boundary converts, inline, with no runtime helper:

- `A64EmitQ2D` narrows binary128 in x10:x11 to the double in x12, rounding to
  nearest-even (subnormal results, overflow to infinity, NaN quieted);
  `A64EmitD2Q` widens exactly. Both use x10..x15 only. The algorithm was
  checked against exact rational arithmetic on 500,000 patterns before it was
  encoded. Used by symbol loads/stores (EmitLoadVarA64Dest, EmitStoreVarA64),
  IR_LOAD_MEM/IR_STORE_MEM, call arguments and results.
- AAPCS64 calls: a long double is ONE V register, the whole q (ABIA64ArgDesc:
  FP, 16 bytes), or 16 bytes at a 16-aligned stack slot; it returns in q0. The
  callee spills `str q[n]`, the epilogue loads `ldr q0`. An HFA of long
  doubles is an HFA (ABIA64WalkHfa no longer refuses tyExtended): q registers,
  `ldr/str q` at a 16-byte stride, and a 16-aligned stack slot when the bank is
  full (ABIA64ParamAlign16 counts a 16-aligned HFA of any size).
- Varargs: the variadic prologue's FP save area is now AAPCS64's own, eight
  q slots of 16 at +64 (`__pxx_va_save` is 192 bytes on aarch64), so a long
  double keeps all 16 bytes. `__pxx_va_arg_a64_fp` and `__pxx_va_arg_agg_a64`
  step 16; the new `__pxx_va_arg_a64_ld` reads a q slot or a 16-aligned
  overflow slot.
- Static data (global initialisers, --emit-obj) gives the binary128 bytes.

Tests: c_long_double_binary128_storage (layout, bytes, calls, HFAs, va_arg,
crtl %L/strtold/sscanf; same values as the x86-64 build), and
c_long_double_mixed_link_a64: a pxx object and a clang object (no long double
arithmetic on the clang side, so no compiler-rt) linked by `pascal26 --link`.
Arguments, the ninth on the stack, a callback into pxx, fields, globals,
static data bytes, HFAs in registers and spilled, and va_arg in both
directions all agree with clang's placement. -O0/-O2/-O3 give the same output.

Not here: a struct RESULT holding long doubles. pxx returns every aarch64
struct through x8, an HFA of doubles included, where AAPCS64 uses x0/x1 or
v registers; that is
bug-c-aarch64-returns-a-small-struct-through-x8-where-aapcs64-uses-x0-x1 and
not specific to long double. A long double operand to GNU inline asm is
refused by name (the asm operands are pinned to x10..x15, the converters'
scratch).

## Stage 3, riscv32: storage done, call ABI not yet (2026-12-05, claude-pxx)

riscv32 `long double` is binary128 in a 16/16 slot (clang
--target=riscv32-linux-gnu: `struct {char; long double; int}` is 48 bytes,
offsets 16 and 32), which pxx now matches. The value is still a double held in
a0:a1, as before; every memory boundary converts:

- softfloat.pas gained `__pxx_q2d_ld(p)` and `__pxx_d2q_st(a, p)`: binary128
  bytes to double and back, rounding to nearest-even, subnormals, infinities
  and NaNs. Checked against a Python Fraction oracle on 60,000 patterns: 0 bad.
- ir_codegen_riscv32: tyExtended loads and stores (variables, IR_LOAD_MEM,
  IR_STORE_MEM) go through the kernels; arithmetic, conversions, compares and
  negation treat it as a double.
- The callee spill (the shared one and the C one) takes the two argument words
  into the slot's upper half, then converts after every register is spilled. A
  result goes back in a0:a1. Arg32Class gives a riscv32 long double the
  double class; va_arg reads a double-shaped slot.

Test: c_long_double_binary128_storage on riscv32 at -O0/-O2/-O3, against the
same expected output as x86-64 and aarch64. The other riscv32 C rows give the
same output as master, and Pascal Extended on riscv32 is unchanged (8 bytes).

## Stage 3, riscv32: the call convention (2026-12-05, claude-pxx)

Now the psABI's, measured against riscv32-esp-elf-gcc 15.2 (and clang 21,
which agrees):

- An argument, named or variadic, is passed BY REFERENCE: IRLowerCallArg
  stores the value into a private 16-byte temp (the store converts to
  binary128) and passes its address in one word (Arg32Class: A32_WORD). The
  callee spill (cparser.inc) keeps the word, then copies the 16 bytes into
  its slot once every register is spilled. va_arg reads a pointer word and
  dereferences it.
- A result comes back through a hidden pointer in a0, argument word 0. The
  caller (IREmitNodeRISCV32's entry, for IR_CALL and IR_CALL_IND) reserves 16
  bytes, the call arm passes their address as word 0 (Rv32LdRetPending), and
  the value is read back through the q->d kernel. The callee stashes a0 in
  ProcLdRetPtrSym and the epilogue copies the Result slot through it.
  va_start's named-word count includes that word.
- The shared (Pascal) spill arm is back as it was: only C makes tyExtended on
  riscv32 (Pascal's Extended is a double there).

Linking the mixed test found a pre-existing riscv32 bug, fixed in the same
change: a double or int64 wholly on the stack was not 8-byte aligned
(bug-a-riscv32-stack-doubles-are-not-8-byte-aligned).

Test: c_long_double_mixed_link_rv32, the aarch64 mixed test's source and
expected output against a gcc object (gcc links it; there is no riscv32
--link). Arguments, nine of them, a callback into pxx, fields, globals,
static data bytes, structs of long doubles by value, the stack past seven
doubles, and va_arg both ways, at -O0/-O2/-O3. test-riscv32 passes, and the
c-testsuite gives 220/220 on riscv32 as on master.

## Stage 3, wasm32 (2026-12-05, claude-pxx)

clang --target=wasm32: long double is binary128, 16/16 (`struct {char; long
double; int}` 48 bytes, the field at 16); pxx had 8/24/8 and now matches.
WasmScalarType gives tyExtended an f64 value type; WasmTypeLoad/WasmTypeStore
convert at memory through __pxx_q2d_ld and the new __pxx_d2q_st_pa (address
first, wasm's stack order). softfloat is pulled for a wasm32 C program only
when its tokens say `long double` (the unit is not dead-code dropped there; an
empty program grew 947 bytes otherwise). va_arg reads the caller's f64 slot.

The CALL convention stays pxx's own f64, on purpose: clang passes a long
double as two i64 parameters and returns it through a pointer in parameter 0,
but pxx cannot emit a wasm32 object (--emit-obj refuses the target), so no
pxx function is ever called by, or calls, clang-compiled wasm. Should wasm32
objects arrive, this is where the convention has to change.

Test: c_long_double_binary128_storage on wasm32 at -O0/-O2/-O3, same expected
output. test-wasm32 passes; c-testsuite on wasm32 fails the same nine tests as
master (00187 00189 00200 00204 00206 00207 00212 00216 00220).

Stage 3 is done on every target that has a binary128 long double.
Remaining: stage 2 (precision) everywhere.


## Closed 2026-12-05 (claude-pxx)

Stages 1 and 3 are done on every target with a wider long double: size,
layout, bytes and (where pxx links with gcc/clang objects) the calling
convention agree. Stage 2, precision, is not silent-wrong (float.h advertises
the double limits) and moves to its own feature:
feature-c-long-double-arithmetic-is-a-doubles.
