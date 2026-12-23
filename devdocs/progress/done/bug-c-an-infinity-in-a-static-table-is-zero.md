---
title: "C: constant initialisers that were silently 0: infinities, builtins, complex"
status: done
area: c-frontend
created: 2026-12-23
prio: 80
---

Silent wrong values, all fixed 2026-12-23:

- `double t[] = { __builtin_inf (), -INFINITY, NAN }` was all zeros (glibc's
  math.h macros are these builtins). They become float literals before parsing
  (CRewriteInfNan). crtl's INFINITY, HUGE_VAL and NAN are the builtins too.
- `1.0 / 0.0` folded to 0; `3 / 2 + 0.25` to 1.75 (gcc 1.25);
  `sizeof (double) / 3` in a double to 0.
- `__builtin_fabs`, `copysign`, `abs`, `bswap16/32/64`, `strlen` in a table read
  as 0 and shifted the elements after them; copysign hung the compiler. Any
  other call is an error now.
- `double _Complex z = 1.0;` at file scope was 0, and as a local crashed; an
  element of another complex type copied garbage. Unary minus on a complex
  value, and `__real__` / `__imag__`, work.

Integer constants that compare or test floats (`int v = 2.0 > 1.0;`, `!0.5`,
`0.5 && 1`, `0.5 ? 3 : 4`; also enums, array sizes, bit-field widths,
_Static_assert and case labels) gave wrong values or were refused; the integer
folder hands them to the float folder now (CConstTestsFloat).

Open: `__builtin_sqrt` of a constant is refused in an initialiser (gcc folds it).

Rows c_constant_infinity_and_complex_tables, c_complex_initialisers,
c_constant_initialiser_folding, c_weak_const_baked,
c_integer_constants_testing_floats.
