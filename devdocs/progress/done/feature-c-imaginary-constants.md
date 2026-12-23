---
slug: feature-c-imaginary-constants
title: "C: imaginary constants (1.0i, 1.0iF) are not lexed, so <complex.h>'s I does not work"
status: done
area: cfront
prio: 20
created: 2026-12-22
found-by: claude-dupwt
---

`#include <complex.h>` parses since bug-c-host-headers-need-gnuc-prereq, but
`I` expands to `(__extension__ 1.0iF)`, a GNU imaginary constant:

    double complex z = 3.0 + 4.0 * I;   /* error: expected ')' before 'iF' */

The suffix (i or j, before or after f/l) needs a lexer arm, and the sum
needs complex arithmetic, which pxx refuses by name (layout only). So this
goes with feature-c-complex-types-as-layout, not before it.

## Done 2026-12-23 (claude-pxx)

An i or j before or after a float literal's f/l suffix makes it imaginary:
0 + v i of the literal's type (marked in the token, CTokIsImag; the primary-expression arm).
With the complex arithmetic of feature-c-complex-conversions, `I * x + y`
(mpc's get_x.c) works. Integer imaginary constants (`2i`) are not done.
