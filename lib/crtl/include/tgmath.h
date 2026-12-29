/* SPDX-License-Identifier: MPL-2.0 */
/* C99 type-generic math: the function by the type of its argument, an integer
   as a double. With several arguments their sum decides, as the usual
   conversions do. A complex argument goes to the complex function where there is one.
   feature-crtl-tgmath */
#ifndef _PXX_TGMATH_H
#define _PXX_TGMATH_H
#include <math.h>
#include <complex.h>

/* a value of the type an argument counts as: an integer is a double */
#define __pxx_tgv(x) _Generic((x), float: 0.0f, long double: 0.0L, float _Complex: (float _Complex)0, double _Complex: (double _Complex)0, default: 0.0)
#define __pxx_tg1(n, x) (_Generic((x), float: n##f, default: n)(x))
#define __pxx_tg2(n, x, y) (_Generic(__pxx_tgv(x) + __pxx_tgv(y), float: n##f, default: n)(x, y))
#define __pxx_tgr(n, x, a) (_Generic((x), float: n##f, default: n)(x, a))
#define __pxx_tgc(n, c, x) (_Generic((x), float: n##f, float _Complex: c##f, double _Complex: c, default: n)(x))

#define acos(x) __pxx_tgc(acos, cacos, x)
#define acosh(x) __pxx_tgc(acosh, cacosh, x)
#define asin(x) __pxx_tgc(asin, casin, x)
#define asinh(x) __pxx_tgc(asinh, casinh, x)
#define atan(x) __pxx_tgc(atan, catan, x)
#define atanh(x) __pxx_tgc(atanh, catanh, x)
#define cos(x) __pxx_tgc(cos, ccos, x)
#define cosh(x) __pxx_tgc(cosh, ccosh, x)
#define exp(x) __pxx_tgc(exp, cexp, x)
#define log(x) __pxx_tgc(log, clog, x)
#define sin(x) __pxx_tgc(sin, csin, x)
#define sinh(x) __pxx_tgc(sinh, csinh, x)
#define sqrt(x) __pxx_tgc(sqrt, csqrt, x)
#define tan(x) __pxx_tgc(tan, ctan, x)
#define tanh(x) __pxx_tgc(tanh, ctanh, x)
#define fabs(x) __pxx_tgc(fabs, cabs, x)
#define pow(x, y) (_Generic(__pxx_tgv(x) + __pxx_tgv(y), float: powf, float _Complex: cpowf, double _Complex: cpow, default: pow)(x, y))

#define cbrt(x) __pxx_tg1(cbrt, x)
#define ceil(x) __pxx_tg1(ceil, x)
#define erf(x) __pxx_tg1(erf, x)
#define erfc(x) __pxx_tg1(erfc, x)
#define exp2(x) __pxx_tg1(exp2, x)
#define expm1(x) __pxx_tg1(expm1, x)
#define floor(x) __pxx_tg1(floor, x)
#define ilogb(x) __pxx_tg1(ilogb, x)
#define lgamma(x) __pxx_tg1(lgamma, x)
#define llrint(x) __pxx_tg1(llrint, x)
#define llround(x) __pxx_tg1(llround, x)
#define log10(x) __pxx_tg1(log10, x)
#define log1p(x) __pxx_tg1(log1p, x)
#define log2(x) __pxx_tg1(log2, x)
#define logb(x) __pxx_tg1(logb, x)
#define lrint(x) __pxx_tg1(lrint, x)
#define lround(x) __pxx_tg1(lround, x)
#define nearbyint(x) __pxx_tg1(nearbyint, x)
#define rint(x) __pxx_tg1(rint, x)
#define round(x) __pxx_tg1(round, x)
#define tgamma(x) __pxx_tg1(tgamma, x)
#define trunc(x) __pxx_tg1(trunc, x)
#define atan2(x, y) __pxx_tg2(atan2, x, y)
#define copysign(x, y) __pxx_tg2(copysign, x, y)
#define fdim(x, y) __pxx_tg2(fdim, x, y)
#define fmax(x, y) __pxx_tg2(fmax, x, y)
#define fmin(x, y) __pxx_tg2(fmin, x, y)
#define fmod(x, y) __pxx_tg2(fmod, x, y)
#define hypot(x, y) __pxx_tg2(hypot, x, y)
#define nextafter(x, y) __pxx_tg2(nextafter, x, y)
#define remainder(x, y) __pxx_tg2(remainder, x, y)
#define frexp(x, a) __pxx_tgr(frexp, x, a)
#define ldexp(x, a) __pxx_tgr(ldexp, x, a)
#define scalbn(x, a) __pxx_tgr(scalbn, x, a)
#define scalbln(x, a) __pxx_tgr(scalbln, x, a)
#define nexttoward(x, a) __pxx_tgr(nexttoward, x, a)
#define fma(x, y, z) (_Generic(__pxx_tgv(x) + __pxx_tgv(y) + __pxx_tgv(z), float: fmaf, default: fma)(x, y, z))
#define remquo(x, y, q) (_Generic(__pxx_tgv(x) + __pxx_tgv(y), float: remquof, default: remquo)(x, y, q))

#define carg(x) (_Generic((x), float: cargf, float _Complex: cargf, default: carg)(x))
#define cimag(x) (_Generic((x), float: cimagf, float _Complex: cimagf, default: cimag)(x))
#define conj(x) (_Generic((x), float: conjf, float _Complex: conjf, default: conj)(x))
#define cproj(x) (_Generic((x), float: cprojf, float _Complex: cprojf, default: cproj)(x))
#define creal(x) (_Generic((x), float: crealf, float _Complex: crealf, default: creal)(x))

#endif
