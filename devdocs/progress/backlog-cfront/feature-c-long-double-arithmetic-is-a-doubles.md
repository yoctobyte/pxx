---
track: C
type: feature
prio: 30
status: backlog
blocked-by: []
found: 2026-12-05
found-by: claude-pxx
summary: "C long double has gcc's size, layout, bytes and calling convention on every target (bug-c-long-double-is-8-bytes-in-pxx-and-16-in-gcc, done), but its ARITHMETIC is a double's. float.h says so (LDBL_MANT_DIG 53, LDBL_EPSILON = DBL_EPSILON), so this is a missing feature, not a silent-wrong one: `1.0L/3` prints 0.33333333333333331483 where gcc prints ...333334 on x86-64."
---

# C `long double` arithmetic is a double's

Split from bug-c-long-double-is-8-bytes-in-pxx-and-16-in-gcc on 2026-12-05,
when its stage 1 (x87 80-bit storage: x86-64, i386) and stage 3 (binary128
storage: aarch64, riscv32, wasm32) were done. That ticket's stage 2 is this
one.

## Done 2026-12-23: x86-64 arithmetic at 80 bits

On x86-64 a C (and C++) `long double` is computed on the x87: literals from
their text, tables, + - * /, compares, integer and float conversions, calls
and varargs. A node's value is ten bytes in rax + edx (X80EmitValue,
compiler/ir_codegen_x80.inc); a consumer that does not know the type still
gets a double. Constants fold in compiler/x80num.inc. crtl has sqrtl, fabsl,
floorl, ceill, roundl, truncl, fmodl, frexpl, modfl, copysignl, ldexpl,
lrintl, llrintl, lroundl and llroundl at 80 bits, bit for bit glibc's on
12,285 results; isinf, isfinite, fpclassify and isnormal go by the long
double's own range. Random programs agree with gcc (tests
c_long_double_80_bits, c_long_double_80_bits_math).

crtl's printf (%Lf %Le %Lg %La), strtold and scanf %Lf, and float.h's LDBL_*
are the 80-bit type's too (test c_crtl_long_double_text, against glibc).

C++ and --system-libs programs call libm's powl, expl, sinl, ... (cxx17 test
long_double_math_is_libms_80_bit); _Complex long double and a struct of one
long double cross calls as gcc passes them (c_x87_aggregates_across_objects).

Still open: powl, expl, logl, sinl ... in crtl itself (macros for the double
functions), i386's x87, and binary128 on the other targets.

## What held before

Every target keeps a long double's VALUE as a double and converts at memory:
x87 `fld`/`fstp tbyte` on x86-64 and i386, softfloat's `__pxx_q2d_ld` /
`__pxx_d2q_st` on the binary128 targets. The bytes in memory, the sizes, the
field offsets and the calling conventions (where pxx can link with gcc/clang
objects) agree with gcc and clang; a value that is exact in a double
round-trips exactly. float.h advertises the double's limits, so a program that
asks gets the truth.

```
pxx (x86-64, aarch64, riscv32): LDBL_MANT_DIG 53  1.0L/3 = 0.33333333333333331483
gcc x86-64:                     LDBL_MANT_DIG 64  1.0L/3 = 0.33333333333333333334
```

## What the feature is

- x86-64 / i386: keep the value on the x87 stack or in an 80-bit temp
  through arithmetic, compares and conversions (a value model change: today a
  long double is in xmm0 between memory boundaries).
- aarch64 / riscv32 / wasm32: binary128 soft arithmetic (add, sub, mul, div,
  compare, int and double conversions), the work compiler-rt's __addtf3 family
  does; the values would live as 16-byte temps.
- crtl: %Lf/%Le/%Lg printing and strtold at full precision, and float.h's
  LDBL_* per target.

## Who needs it

Nothing measured yet. tcc's float constant parsing uses long double (see
done/bug-c-crtl-long-double-math.md), and works with double precision for the
constants it meets. Pick this up when a real program needs the extra bits.
