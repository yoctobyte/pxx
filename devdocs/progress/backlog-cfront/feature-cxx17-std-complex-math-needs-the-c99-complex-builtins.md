---
title: "C++17: std::complex math (abs, arg, exp, sqrt, pow ...) needs the C99 complex builtins"
status: open
area: cxx17-frontend / cfront
created: 2026-12-23
---

libstdc++ 15's `<complex>`, with `_GLIBCXX_USE_C99_COMPLEX` (set by
c++config.h on glibc), writes `std::abs (complex<double>)` as
`__builtin_cabs (__z.__rep ())`, and likewise arg, exp, log, sqrt, pow, sin,
cos, tan and the hyperbolic and inverse functions: `__builtin_c<fn>`,
`__builtin_c<fn>f` and `__builtin_c<fn>l`, about 20 of each.

pxx's C front models `_Complex T` as layout only (struct __pxx_complex_*,
lib/crtl/include/pxx/complex_types.h): no arithmetic and no complex
builtins. So any program calling them fails at the C stage:

    #include <complex>
    std::complex<double> z (3, -4);
    std::printf ("%.1f\n", std::abs (z));   // g++: 5.0
    // pxx: error: call to undeclared function: __builtin_cabs

What already works, since claude/cxreal (2026-12-23): construction,
real ()/imag () and their setters, copies, and `__real__`/`__imag__`.

Ways to do it, not chosen yet:
- Lower `__builtin_c<fn>` to the libm functions (glibc has cabs, cexp,
  ...), passing the struct as gcc passes a _Complex: SysV passes
  `_Complex double` in two SSE registers, which a struct of two doubles
  also gets, but `_Complex float` packs into ONE xmm (8 bytes, class SSE)
  just as `struct {float, float}` does. Check long double (x87 class,
  memory), and the other targets' ABIs.
- Or complex arithmetic in the C front (also needed for C code using `*`
  on complex values, refused today with "complex arithmetic is not
  supported").

Neither fmt nor json needs it: fmt std-test formats complex values
through real ()/imag ().
