---
title: "C++17: std::complex<long double> math still needs the C99 complex builtins"
status: done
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

## 2026-12-23: float and double done

claude/inlinespec: `__builtin_c<fn>` and `__builtin_c<fn>f` are libm's
`c<fn>` / `c<fn>f` (CxgComplexLibm in cxx_emit; prototypes declared once),
bound to libm.so.6 (CIsComplexLibmName in cparser); sema types the results
(cabs/carg the part type, the others the complex). Two more bugs were in the
way: `_Complex T` had no Itanium mangling (`i`), so libstdc++'s
__complex_abs (complex<double>) and (complex<float>) were one function, now
`C <T>`; and the builtins were typed int. Test:
cpp17/std_complex_math_calls_the_libm_complex_functions.

## 2026-12-23: long double done

`__builtin_c<fn>l` is libm's `c<fn>l` too, on x86-64: pxx's long double is 80
bits now, and a _Complex long double result comes back in st0 and st1
(ABIX64SysVRet). Test: cpp17/long_double_math_is_libms_80_bit.
