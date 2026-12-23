---
title: "C: a cast to a _Complex type (complex conversion) is refused"
status: done
area: cfront
created: 2026-12-22
summary: "pxx models _Complex as layout only (feature-c-complex-types-as-layout, done). fmt's std-test, compiled --cxx17, now reaches the C stage and stops: `C: a cast to a _Complex type: complex conversion is not supported`. libstdc++'s std::complex<double> holds a `__complex__ double` and converts into it."
---

Found 2026-12-22 while fixing fmt std-test's `visit` (5bf343cae8). The
C++ part of std-test now gets through; the emitted C fails at a cast to
`_Complex double` (the line number in the generated C was 5957).

Repro: compile fmt/test/std-test.cc --cxx17 (fmt corpus under
/data/tmp/testtmp/dupwt/repos/fmt, flags as /data/tmp/nj-red/fmtc/census7.py),
or a C file with `double _Complex z = (double _Complex) 1.0;`.

Needs: real -> complex conversion (imaginary 0), complex -> complex between
float/double/long double, and probably __real__/__imag__ and arithmetic
next. Not taken yet; written down per the owner's 12-22 "less testing,
ticket it" rule.

## Progress 2026-12-22

Real -> complex casts work (CUnionCastLiteral: zeroed temporary, the
real part takes the value); test c_a_real_value_cast_to_a_complex_type_is_its_real_part.
A cast between two different complex types is now refused by name (it was
an identity). Left: complex -> complex per part, __real__/__imag__,
arithmetic. Also: `#include <complex.h>` fails in #if because the host
bits/floatn.h needs __GNUC_PREREQ and __glibc_clang_prereq, which crtl's
empty features.h does not define (bug-c-host-headers-need-gnuc-prereq).

## Progress 2026-12-23 (claude-pxx)

Complex arithmetic, lowered to the parts in the C front (CComplexBinop,
cparser.inc): + - * / between complex and complex or real operands, and
== !=. Each operand is evaluated once into a temporary; its parts are
converted to the result's element type (the usual arithmetic conversions:
long double > double > float, an integer takes the other's); the result
is a compound literal of the complex record. A real operand stays real, as
gcc computes it: r * (a + bi) is ra + rbi. / is Smith's method.

Conversions between complex types per part (CComplexConvert): on a cast,
an assignment (and a real value assigned to a complex object), and a
return from a complex function.

GNU imaginary constants (feature-c-imaginary-constants): an i or j before
or after the f/l suffix of a float literal, so complex.h's
`I` = `(__extension__ 1.0iF)` works. The lexer marks the token itself
(SLen -1, read by CTokIsImag): a side list of token indexes went stale
when declarations were split. The primary-expression arm makes 0 + v i.

Not modelled: Annex G's infinity and NaN recovery in * and / (gcc's
__muldc3, __divdc3), so a product or quotient with an infinite or NaN
part can differ from gcc's. Integer imaginary constants (`2i`) and
`_Complex int` stay refused. __real__ / __imag__ are not done.

Test: c_complex_arithmetic_and_imaginary_constants (Makefile row
c_cplxarith26; mpc's get_x.c shape, I * x + y returned as double and long
double complex), matching gcc.
