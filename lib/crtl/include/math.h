/* SPDX-License-Identifier: Zlib */
#ifndef PXX_CRTL_MATH_H
#define PXX_CRTL_MATH_H 1

/* The M_* constants. Absent from this header until now, which was a SILENT
   wrong-value bug rather than a compile error: an undeclared identifier used as
   a value is treated as 0, so `M_PI` quietly became 0.0 and any geometry built
   on it came out plausible-looking and wrong. Found via vendored pdfgen, whose
   circle routine computes the Bezier offset (4/3)*(M_SQRT2-1)*r — with M_SQRT2
   at zero that is -1.333*r instead of +0.552*r, wrong in both sign and
   magnitude, so every circle it drew was garbage.

   Defined unconditionally, not behind _XOPEN_SOURCE/_USE_MATH_DEFINES the way
   glibc gates them. Real-world C reaches for M_PI constantly and often without
   setting any feature-test macro, and compiling real code as-is is the point;
   a program that DOES set the macro is unaffected either way.

   Values are the exact glibc spellings (20+ significant digits, deliberately
   past double precision so the nearest double is what gets stored). */
#define M_E        2.7182818284590452354   /* e */
#define M_LOG2E    1.4426950408889634074   /* log_2 e */
#define M_LOG10E   0.43429448190325182765  /* log_10 e */
#define M_LN2      0.69314718055994530942  /* log_e 2 */
#define M_LN10     2.30258509299404568402  /* log_e 10 */
#define M_PI       3.14159265358979323846  /* pi */
#define M_PI_2     1.57079632679489661923  /* pi/2 */
#define M_PI_4     0.78539816339744830962  /* pi/4 */
#define M_1_PI     0.31830988618379067154  /* 1/pi */
#define M_2_PI     0.63661977236758134308  /* 2/pi */
#define M_2_SQRTPI 1.12837916709551257390  /* 2/sqrt(pi) */
#define M_SQRT2    1.41421356237309504880  /* sqrt(2) */
#define M_SQRT1_2  0.70710678118654752440  /* 1/sqrt(2) */

/* Double-precision C math surface used by lua/sqlite. These resolve to libm/libc
   at link time via the external-symbol path; the declarations let the C frontend
   parse calls to them as functions rather than rejecting them as undeclared. */

extern double fabs(double x);
extern double floor(double x);
extern double ceil(double x);
extern double trunc(double x);
extern double round(double x);
extern double rint(double x);
extern double nearbyint(double x);
extern long lrint(double x);
extern long long llrint(double x);
/* lround/llround: round() then convert. NOT lrint — lrint follows the current
   rounding mode, lround is always half-away-from-zero, and splitting the pair
   was the odd part of the previous state (lrint existed, lround did not). */
extern long lround(double x);
extern long long llround(double x);
extern double sqrt(double x);
extern double cbrt(double x);
extern double sin(double x);
extern double cos(double x);
extern double tan(double x);
extern double asin(double x);
extern double acos(double x);
extern double atan(double x);
extern double atan2(double y, double x);
extern double sinh(double x);
extern double cosh(double x);
extern double tanh(double x);
/* exp / log2 / log10 / sin / cos / tan / sinh / cosh / tanh / hypot were
   defined under `__crtl_`-prefixed names and reached through function-like
   macros here, because the C name collided CASE-INSENSITIVELY with the Pascal
   RTL's Exp/Log2/Sin/... when the two were linked side by side: with two
   visible definitions the call bound to the wrong one and the arguments never
   arrived. That hazard is gone — `pxxcio.pas` no longer `uses math`, so the
   Pascal RTL is not in scope for an ordinary C program at all, and each of the
   ten now binds its own C body (measured per name, 2026-08-14 and again on the
   de-prefixing, 2026-08-16). They are ordinary C functions again.
   task-c-retire-the-crtl-name-dodge-prefixes */
extern double exp(double x);
extern double exp2(double x);
extern double exp10(double x);   /* GNU, C23 */
extern float exp10f(float x);
extern double log(double x);
extern double log2(double x);
extern double log10(double x);
extern double pow(double x, double y);
extern double fmod(double x, double y);
extern double frexp(double x, int *e);
extern double ldexp(double x, int e);
/* The `l` variants: ldexpl is a real long double function; the rest are
   macros onto the double ones (precision is double's for now). */
extern long double ldexpl(long double x, int e);
/* The rest are function-like macros, not externs: under --system-libs
   (__PXX_SYSTEM_MATH__) an extern sqrtl would bind glibc's 80-bit long
   double sqrtl, whose ABI (x87 stack) is not pxx's 8-byte long double. Not
   static inline either: pxx emits an unused inline body, so every <math.h>
   user would reference round/llround/... that crtl does not define and be
   warned about a host-libc import (csystem_libs_granular_math_b112). A macro
   names the double function only where a program calls the l one.
   libxkbcommon's bench.c: llroundl(sqrtl(...)).
   feature-crtl-long-double-math-aliases */
#if defined(__x86_64__)
/* at 80 bits, functions as in C; the macros below are the double ones */
extern long double sqrtl(long double x);
extern long double fabsl(long double x);
extern long double floorl(long double x);
extern long double ceill(long double x);
extern long double roundl(long double x);
extern long lroundl(long double x);
extern long long llroundl(long double x);
extern long double truncl(long double x);
extern long double fmodl(long double x, long double y);
extern long double frexpl(long double x, int *e);
extern long double modfl(long double x, long double *ip);
extern long double copysignl(long double x, long double y);
extern long lrintl(long double x);
extern long long llrintl(long double x);
#else
#define sqrtl(x) ((long double)sqrt(x))
#define fabsl(x) ((long double)fabs(x))
#define floorl(x) ((long double)floor(x))
#define ceill(x) ((long double)ceil(x))
#define roundl(x) ((long double)round(x))
#define lroundl(x) lround(x)
#define llroundl(x) llround(x)
#define truncl(x) ((long double)trunc(x))
#define fmodl(x, y) ((long double)fmod(x, y))
#define frexpl(x, e) ((long double)frexp(x, e))
extern long double modfl(long double x, long double *ip);
#define copysignl(x, y) ((long double)copysign(x, y))
#endif
#if defined(__x86_64__) && defined(__PXX_SYSTEM_MATH__)
/* glibc's, at 80 bits */
extern long double powl(long double x, long double y);
extern long double expl(long double x);
extern long double logl(long double x);
extern long double log2l(long double x);
extern long double log10l(long double x);
extern long double sinl(long double x);
extern long double cosl(long double x);
extern long double tanl(long double x);
extern long double atanl(long double x);
extern long double atan2l(long double y, long double x);
#else
#define powl(x, y) ((long double)pow(x, y))
#define expl(x) ((long double)exp(x))
#define logl(x) ((long double)log(x))
#define log2l(x) ((long double)log2(x))
#define log10l(x) ((long double)log10(x))
#define sinl(x) ((long double)sin(x))
#define cosl(x) ((long double)cos(x))
#define tanl(x) ((long double)tan(x))
#define atanl(x) ((long double)atan(x))
#define atan2l(y, x) ((long double)atan2(y, x))
#endif
extern double modf(double x, double *iptr);
extern double hypot(double x, double y);
extern double copysign(double x, double y);
extern double nextafter(double x, double y);
extern float nextafterf(float x, float y);

extern int isnan(double x);
extern int isinf(double x);

/* fpclassify and isnormal (C99 7.12.3), by the bits. A float argument is
   classified as a float -- promoting it would turn a float subnormal into a
   normal double -- so the macros pick by sizeof. The helpers call nothing,
   so an unused one leaves no undefined symbol (libinput's filter code:
   isnormal). FP_* are glibc's values, so --system-libs objects agree.
   feature-crtl-fpclassify-and-isnormal */
#define FP_NAN       0
#define FP_INFINITE  1
#define FP_ZERO      2
#define FP_SUBNORMAL 3
#define FP_NORMAL    4
static inline int __pxx_fpclassify(double x)
{
    union { double d; unsigned long long u; } v;
    unsigned long long e, m;
    v.d = x;
    e = (v.u >> 52) & 0x7ffULL;
    m = v.u & 0xfffffffffffffULL;
    if (e == 0x7ff) return m ? FP_NAN : FP_INFINITE;
    if (e == 0) return m ? FP_SUBNORMAL : FP_ZERO;
    return FP_NORMAL;
}
static inline int __pxx_fpclassifyf(float x)
{
    union { float f; unsigned int u; } v;
    unsigned int e, m;
    v.f = x;
    e = (v.u >> 23) & 0xffu;
    m = v.u & 0x7fffffu;
    if (e == 0xff) return m ? FP_NAN : FP_INFINITE;
    if (e == 0) return m ? FP_SUBNORMAL : FP_ZERO;
    return FP_NORMAL;
}
#if defined(__x86_64__)
/* a long double by its own range: 1e4000L is finite and normal */
#define fpclassify(x) (sizeof(x) == sizeof(float) ? __pxx_fpclassifyf(x) \
  : sizeof(x) == sizeof(long double) \
    ? __builtin_fpclassify(FP_NAN, FP_INFINITE, FP_NORMAL, FP_SUBNORMAL, FP_ZERO, (x)) \
    : __pxx_fpclassify(x))
#else
#define fpclassify(x) (sizeof(x) == sizeof(float) ? __pxx_fpclassifyf(x) : __pxx_fpclassify(x))
#endif
#define isnormal(x) (fpclassify(x) == FP_NORMAL)

/* float (single) variants (C99) + fmin/fmax — see src/math.c */
extern float fabsf(float x);
extern float sqrtf(float x);
extern float sinf(float x);
extern float cosf(float x);
extern float tanf(float x);
extern float asinf(float x);
extern float acosf(float x);
extern float atanf(float x);
extern float atan2f(float y, float x);
extern float floorf(float x);
extern float ceilf(float x);
extern float fmodf(float x, float y);
extern float powf(float b, float e);
extern float expf(float x);
extern float logf(float x);
extern float log2f(float x);
extern float truncf(float x);
extern float roundf(float x);
extern float fminf(float a, float b);
extern float fmaxf(float a, float b);
extern double fmin(double a, double b);
extern double fmax(double a, double b);

/* C99 additions the QuickJS bring-up needs (feature-c-corpus-quickjs).
 * isfinite/signbit are functions here, not type-generic macros — fine for
 * double-typed call sites, which is all the corpus uses. */
extern double scalbn(double x, int e);          /* == ldexp for binary FP */
extern int    isfinite(double x);
/* BSD finite() (isfinite's old name) and GNU sincos(): xedit's lisp and
   xclock use them. */
extern int    finite(double x);
extern int    finitef(float x);
extern void   sincos(double x, double *s, double *c);
extern void   sincosf(float x, float *s, float *c);
extern int    signbit(double x);
/* On the system-library path (an --emit-obj --system-libs object linked
   against the host libc) the bodies above are libc's, and glibc has no
   `isfinite` or `signbit` symbol -- both are macros there, over finite() and
   __signbit(), which it does export. Spelled the same way here, so such an
   object imports names that exist (wlroots' wlr_cursor.c). isnan and isinf
   glibc exports as they are. bug-c-system-libs-objects-import-crtl-only-names */
#ifdef __PXX_SYSTEM_MATH__
extern int __signbit(double x);
#define isfinite(x) finite(x)
#define signbit(x) __signbit(x)
#endif
/* __has_builtin: a pinned compiler older than the builtins keeps the functions.
   Through __crtl_has_builtin, because a compiler without the operator at all
   (gcc before 10: the gcc 4.7 recipe builds libstdc++ against these headers)
   rejects `#if __has_builtin(x)` as a syntax error; __has_builtin itself stays
   undefined there for the program's own tests. */
#ifdef __has_builtin
#define __crtl_has_builtin(x) __has_builtin(x)
#else
#define __crtl_has_builtin(x) 0
#endif
#if defined(__x86_64__) && !defined(__cplusplus) && __crtl_has_builtin(__builtin_isinf_sign)
/* finite() is isfinite's double function on both library paths */
#undef isfinite
#define isfinite(x) (sizeof(x) == sizeof(long double) ? __builtin_isfinite(x) : finite(x))
#define isinf(x) (sizeof(x) == sizeof(long double) ? __builtin_isinf_sign(x) : isinf(x))
#endif
extern double nan(const char *tag);
extern double remainder(double x, double y);    /* IEEE remainder */
extern double expm1(double x);
extern double log1p(double x);
extern double acosh(double x);
extern double asinh(double x);
extern double atanh(double x);
extern float modff(float x, float *ip);

/* the rest of C99's functions
   feature-crtl-the-rest-of-c99-math */
extern double fma(double x, double y, double z);
extern float fmaf(float x, float y, float z);
extern double fdim(double x, double y);
extern int ilogb(double x);
extern double logb(double x);
extern double scalbln(double x, long n);
extern double nexttoward(double x, long double y);
extern float nexttowardf(float x, long double y);
extern double remquo(double x, double y, int *quo);
extern double erf(double x);
extern double erfc(double x);
extern int signgam;
extern double lgamma(double x);
extern double lgamma_r(double x, int *sg);
extern float lgammaf_r(float x, int *sg);
extern double tgamma(double x);
extern float cbrtf(float x);
extern float sinhf(float x);
extern float coshf(float x);
extern float tanhf(float x);
extern float asinhf(float x);
extern float acoshf(float x);
extern float atanhf(float x);
extern float exp2f(float x);
extern float expm1f(float x);
extern float log10f(float x);
extern float log1pf(float x);
extern float erff(float x);
extern float erfcf(float x);
extern float lgammaf(float x);
extern float tgammaf(float x);
extern float rintf(float x);
extern float nearbyintf(float x);
extern float logbf(float x);
extern int ilogbf(float x);
extern long lrintf(float x);
extern long lroundf(float x);
extern long long llrintf(float x);
extern long long llroundf(float x);
extern float hypotf(float x, float y);
extern float fdimf(float x, float y);
extern float copysignf(float x, float y);
extern float remainderf(float x, float y);
extern float remquof(float x, float y, int *q);
extern float frexpf(float x, int *e);
extern float ldexpf(float x, int e);
extern float scalbnf(float x, int e);
extern float scalblnf(float x, long e);
extern float nanf(const char *tag);
#define FP_ILOGB0   (-2147483647 - 1)
#define FP_ILOGBNAN (-2147483647 - 1)
/* The `l` ones: glibc's at 80 bits on the system-library path, macros onto the
   double ones otherwise, as powl above. */
#if defined(__x86_64__) && defined(__PXX_SYSTEM_MATH__)
extern long double asinl(long double x);
extern long double acosl(long double x);
extern long double sinhl(long double x);
extern long double coshl(long double x);
extern long double tanhl(long double x);
extern long double asinhl(long double x);
extern long double acoshl(long double x);
extern long double atanhl(long double x);
extern long double cbrtl(long double x);
extern long double exp2l(long double x);
extern long double expm1l(long double x);
extern long double log1pl(long double x);
extern long double logbl(long double x);
extern int ilogbl(long double x);
extern long double erfl(long double x);
extern long double erfcl(long double x);
extern long double lgammal(long double x);
extern long double tgammal(long double x);
extern long double rintl(long double x);
extern long double nearbyintl(long double x);
extern long double hypotl(long double x, long double y);
extern long double fdiml(long double x, long double y);
extern long double fmaxl(long double x, long double y);
extern long double fminl(long double x, long double y);
extern long double fmal(long double x, long double y, long double z);
extern long double remainderl(long double x, long double y);
extern long double remquol(long double x, long double y, int *q);
extern long double nextafterl(long double x, long double y);
extern long double scalbnl(long double x, int e);
extern long double scalblnl(long double x, long e);
extern long double nanl(const char *tag);
#else
#define asinl(x) ((long double)asin(x))
#define acosl(x) ((long double)acos(x))
#define sinhl(x) ((long double)sinh(x))
#define coshl(x) ((long double)cosh(x))
#define tanhl(x) ((long double)tanh(x))
#define asinhl(x) ((long double)asinh(x))
#define acoshl(x) ((long double)acosh(x))
#define atanhl(x) ((long double)atanh(x))
#define cbrtl(x) ((long double)cbrt(x))
#define exp2l(x) ((long double)exp2(x))
#define expm1l(x) ((long double)expm1(x))
#define log1pl(x) ((long double)log1p(x))
#define logbl(x) ((long double)logb(x))
#define ilogbl(x) ilogb(x)
#define erfl(x) ((long double)erf(x))
#define erfcl(x) ((long double)erfc(x))
#define lgammal(x) ((long double)lgamma(x))
#define tgammal(x) ((long double)tgamma(x))
#define rintl(x) ((long double)rint(x))
#define nearbyintl(x) ((long double)nearbyint(x))
#define hypotl(x, y) ((long double)hypot(x, y))
#define fdiml(x, y) ((long double)fdim(x, y))
#define fmaxl(x, y) ((long double)fmax(x, y))
#define fminl(x, y) ((long double)fmin(x, y))
#define fmal(x, y, z) ((long double)fma(x, y, z))
#define remainderl(x, y) ((long double)remainder(x, y))
#define remquol(x, y, q) ((long double)remquo(x, y, q))
#define scalbnl(x, e) ldexpl(x, e)
#define scalblnl(x, e) ldexpl(x, (int)(e))
#define nanl(t) ((long double)nan(t))
#endif

/* Constants, as a static initialiser needs (`double t[] = { INFINITY, NAN }`):
   the compiler reads these builtins as float literals. NAN is positive;
   `0.0 / 0.0` has the sign bit set on x86, and printf shows "-nan". */
#if __crtl_has_builtin(__builtin_nanf)
#define HUGE_VAL  (__builtin_huge_val ())
#define HUGE_VALF (__builtin_huge_valf ())
#define HUGE_VALL (__builtin_huge_vall ())
#define INFINITY  (__builtin_inff ())
#define NAN       (__builtin_nanf (""))
#else   /* a pinned compiler from before them */
#define HUGE_VAL  (1e308 * 10.0)
#define HUGE_VALF ((float)HUGE_VAL)
#define HUGE_VALL HUGE_VAL
#define INFINITY  HUGE_VAL
static const union { unsigned long long __crtl_i; double __crtl_d; }
  __crtl_nan_bits = { 0x7ff8000000000000ULL };
#define NAN       (__crtl_nan_bits.__crtl_d)
#endif

/* BSD and SVID names */
extern double significand(double x);
extern double drem(double x, double y);
extern double scalb(double x, double e);
extern double gamma(double x);
extern double nextup(double x);
extern double nextdown(double x);

#endif
