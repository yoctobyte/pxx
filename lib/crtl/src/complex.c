/* SPDX-License-Identifier: Zlib */
/*
 * C99 <complex.h>, written from the standard and from Kahan's "Branch cuts for
 * complex elementary functions": the inverse functions go through the square
 * roots of 1 - z and 1 + z, which keeps the signs of zeros on the cuts. The
 * float and long double forms compute in double, except those that only take
 * a number apart. feature-crtl-complex-h
 */
#include <complex.h>
#include <math.h>

typedef double _Complex zd;

static zd mk(double x, double y) { zd z; ((double *)&z)[0] = x; ((double *)&z)[1] = y; return z; }
#define RE(z) (((double *)&(z))[0])
#define IM(z) (((double *)&(z))[1])

double creal(zd z) { return RE(z); }
double cimag(zd z) { return IM(z); }
double cabs(zd z) { return hypot(RE(z), IM(z)); }
double carg(zd z) { return atan2(IM(z), RE(z)); }
zd conj(zd z) { return mk(RE(z), -IM(z)); }

zd cproj(zd z)
{
  if (isinf(RE(z)) || isinf(IM(z))) return mk(INFINITY, copysign(0.0, IM(z)));
  return z;
}

/* e^x * (c + i*s) without overflow of e^x alone */
static zd expscale(double x, double c, double s)
{
  double e;
  if (x > 700.0 && x < 1500.0) { e = exp(x * 0.5); return mk(e * c * e, e * s * e); }
  e = exp(x);
  return mk(e * c, e * s);
}

zd cexp(zd z)
{
  double x = RE(z), y = IM(z);
  if (y == 0.0) return mk(exp(x), y);
  if (y - y != 0.0) {                              /* an angle that is none */
    if (isinf(x)) return x < 0.0 ? mk(0.0, copysign(0.0, y)) : mk(x, NAN);
    return mk(NAN, NAN);
  }
  if (x == -INFINITY) return mk(copysign(0.0, cos(y)), copysign(0.0, sin(y)));
  if (x == INFINITY) return mk(copysign(x, cos(y)), copysign(x, sin(y)));
  return expscale(x, cos(y), sin(y));
}

zd clog(zd z)
{
  double x = fabs(RE(z)), y = fabs(IM(z)), a, b, r;
  a = x > y ? x : y;
  b = x > y ? y : x;
  if (a > 0.5 && a < 2.0) r = 0.5 * log1p((a - 1.0) * (a + 1.0) + b * b);
  else r = log(hypot(x, y));
  return mk(r, atan2(IM(z), RE(z)));
}

zd csqrt(zd z)
{
  double x = RE(z), y = IM(z), t, k = 1.0;
  if (x == 0.0 && y == 0.0) return mk(0.0, y);
  if (isinf(y)) return mk(INFINITY, y);
  if (isinf(x)) {
    if (x > 0.0) return mk(x, y == y ? copysign(0.0, y) : y);
    return mk(y == y ? 0.0 : y, y == y ? copysign(INFINITY, y) : INFINITY);
  }
  if (fabs(x) > 1e300 || fabs(y) > 1e300) { x *= 0.0625; y *= 0.0625; k = 4.0; }
  else if (fabs(x) < 1e-290 && fabs(y) < 1e-290) { x *= 0x1p+106; y *= 0x1p+106; k = 0x1p-53; }
  if (x >= 0.0) {
    t = sqrt((x + hypot(x, y)) * 0.5);
    return mk(k * t, k * (y / (2.0 * t)));
  }
  t = sqrt((hypot(x, y) - x) * 0.5);
  return mk(k * (fabs(y) / (2.0 * t)), k * copysign(t, y));
}

zd ccosh(zd z)
{
  double x = RE(z), y = IM(z), c, s;
  if (y == 0.0) return mk(cosh(x), copysign(0.0, x) * y);
  if (x == 0.0) return mk(cos(y), y - y == 0.0 ? x * sin(y) : copysign(0.0, x));
  c = cos(y); s = sin(y);
  if (isinf(x)) return y - y == 0.0 ? mk(INFINITY * c, x * s) : mk(INFINITY, NAN);
  if (fabs(x) > 40.0) { z = expscale(fabs(x), c * 0.5, copysign(0.5, x) * s); return z; }
  return mk(cosh(x) * c, sinh(x) * s);
}

zd csinh(zd z)
{
  double x = RE(z), y = IM(z), c, s;
  if (y == 0.0) return mk(sinh(x), y);
  if (x == 0.0) return mk(x, sin(y));
  c = cos(y); s = sin(y);
  if (isinf(x)) return y - y == 0.0 ? mk(x * c, INFINITY * s) : mk(x, NAN);
  if (fabs(x) > 40.0) { z = expscale(fabs(x), copysign(0.5, x) * c, s * 0.5); return z; }
  return mk(sinh(x) * c, cosh(x) * s);
}

zd ctanh(zd z)
{
  double x = RE(z), y = IM(z), t, b, s, r, d;
  if (isinf(x)) return mk(copysign(1.0, x), y - y == 0.0 ? copysign(0.0, sin(2.0 * y)) : copysign(0.0, y));
  if (y - y != 0.0) return mk(x == 0.0 ? x : NAN, NAN);
  if (fabs(x) > 22.0) return mk(copysign(1.0, x), 4.0 * sin(y) * cos(y) * exp(-2.0 * fabs(x)));
  t = tan(y);
  b = 1.0 + t * t;
  s = sinh(x);
  r = sqrt(1.0 + s * s);
  d = 1.0 + b * s * s;
  return mk(b * r * s / d, t / d);
}

/* f(z) = -i g(iz) */
zd csin(zd z) { z = csinh(mk(-IM(z), RE(z))); return mk(IM(z), -RE(z)); }
zd ccos(zd z) { return ccosh(mk(-IM(z), RE(z))); }
zd ctan(zd z) { z = ctanh(mk(-IM(z), RE(z))); return mk(IM(z), -RE(z)); }

static zd far_log(double x, double y)              /* log(2z) for a huge z */
{
  return mk(log(hypot(x * 0.5, y * 0.5)) + 1.3862943611198906188, atan2(y, x));
}

#define HUGE_Z(x, y) (fabs(x) > 1e150 || fabs(y) > 1e150)

zd casin(zd z)
{
  double x = RE(z), y = IM(z);
  zd a, b;
  if (HUGE_Z(x, y)) {
    a = far_log(fabs(x), fabs(y));
    return mk(copysign(1.57079632679489661923 - IM(a), x), copysign(RE(a), y));
  }
  a = csqrt(mk(1.0 - x, -y));
  b = csqrt(mk(1.0 + x, y));
  return mk(atan2(x, RE(a) * RE(b) - IM(a) * IM(b)), asinh(RE(a) * IM(b) - IM(a) * RE(b)));
}

zd cacos(zd z)
{
  double x = RE(z), y = IM(z);
  zd a, b;
  if (HUGE_Z(x, y)) {
    a = far_log(x, fabs(y));
    return mk(IM(a), copysign(RE(a), -y));
  }
  a = csqrt(mk(1.0 - x, -y));
  b = csqrt(mk(1.0 + x, y));
  return mk(2.0 * atan2(RE(a), RE(b)), asinh(RE(b) * IM(a) - IM(b) * RE(a)));
}

zd cacosh(zd z)
{
  double x = RE(z), y = IM(z);
  zd a, b;
  if (HUGE_Z(x, y)) return far_log(x, y);
  a = csqrt(mk(x - 1.0, y));
  b = csqrt(mk(x + 1.0, y));
  return mk(asinh(RE(a) * RE(b) + IM(a) * IM(b)), 2.0 * atan2(IM(a), RE(b)));
}

zd casinh(zd z) { z = casin(mk(-IM(z), RE(z))); return mk(IM(z), -RE(z)); }

zd catanh(zd z)
{
  double x = RE(z), y = IM(z), d, re, im;
  if (x == 0.0) return mk(x, atan(y));
  if (y == 0.0 && fabs(x) <= 1.0) return mk(atanh(x), y);
  if (HUGE_Z(x, y)) {
    d = hypot(x, y);
    return mk(isinf(d) ? copysign(0.0, x) : x / d / d, copysign(1.57079632679489661923, y));
  }
  d = (1.0 - fabs(x)) * (1.0 - fabs(x)) + y * y;
  re = 0.25 * log1p(4.0 * fabs(x) / d);
  im = 0.5 * atan2(2.0 * y, (1.0 - x) * (1.0 + x) - y * y);
  return mk(copysign(re, x), im);
}

zd catan(zd z) { z = catanh(mk(-IM(z), RE(z))); return mk(IM(z), -RE(z)); }

zd cpow(zd x, zd y)
{
  double a, b;
  x = clog(x);
  a = RE(x) * RE(y) - IM(x) * IM(y);
  b = RE(x) * IM(y) + IM(x) * RE(y);
  return cexp(mk(a, b));
}

/* ---- float and long double ------------------------------------------------ */

float crealf(float _Complex z) { return ((float *)&z)[0]; }
float cimagf(float _Complex z) { return ((float *)&z)[1]; }
float cabsf(float _Complex z) { return hypotf(((float *)&z)[0], ((float *)&z)[1]); }
float cargf(float _Complex z) { return (float)atan2(((float *)&z)[1], ((float *)&z)[0]); }
float _Complex conjf(float _Complex z) { ((float *)&z)[1] = -((float *)&z)[1]; return z; }
static zd to_df(float _Complex z) { return mk(((float *)&z)[0], ((float *)&z)[1]); }
static float _Complex of_df(zd v) { float _Complex z; ((float *)&z)[0] = (float)RE(v); ((float *)&z)[1] = (float)IM(v); return z; }
float _Complex cacosf(float _Complex z) { return of_df(cacos(to_df(z))); }
float _Complex casinf(float _Complex z) { return of_df(casin(to_df(z))); }
float _Complex catanf(float _Complex z) { return of_df(catan(to_df(z))); }
float _Complex ccosf(float _Complex z) { return of_df(ccos(to_df(z))); }
float _Complex csinf(float _Complex z) { return of_df(csin(to_df(z))); }
float _Complex ctanf(float _Complex z) { return of_df(ctan(to_df(z))); }
float _Complex cacoshf(float _Complex z) { return of_df(cacosh(to_df(z))); }
float _Complex casinhf(float _Complex z) { return of_df(casinh(to_df(z))); }
float _Complex catanhf(float _Complex z) { return of_df(catanh(to_df(z))); }
float _Complex ccoshf(float _Complex z) { return of_df(ccosh(to_df(z))); }
float _Complex csinhf(float _Complex z) { return of_df(csinh(to_df(z))); }
float _Complex ctanhf(float _Complex z) { return of_df(ctanh(to_df(z))); }
float _Complex cexpf(float _Complex z) { return of_df(cexp(to_df(z))); }
float _Complex clogf(float _Complex z) { return of_df(clog(to_df(z))); }
float _Complex csqrtf(float _Complex z) { return of_df(csqrt(to_df(z))); }
float _Complex cprojf(float _Complex z) { return of_df(cproj(to_df(z))); }
float _Complex cpowf(float _Complex x, float _Complex y) { return of_df(cpow(to_df(x), to_df(y))); }

long double creall(long double _Complex z) { return ((long double *)&z)[0]; }
long double cimagl(long double _Complex z) { return ((long double *)&z)[1]; }
long double cabsl(long double _Complex z) { return hypotl(((long double *)&z)[0], ((long double *)&z)[1]); }
long double cargl(long double _Complex z) { return (long double)atan2(((long double *)&z)[1], ((long double *)&z)[0]); }
long double _Complex conjl(long double _Complex z) { ((long double *)&z)[1] = -((long double *)&z)[1]; return z; }
static zd to_dl(long double _Complex z) { return mk(((long double *)&z)[0], ((long double *)&z)[1]); }
static long double _Complex of_dl(zd v) { long double _Complex z; ((long double *)&z)[0] = (long double)RE(v); ((long double *)&z)[1] = (long double)IM(v); return z; }
long double _Complex cacosl(long double _Complex z) { return of_dl(cacos(to_dl(z))); }
long double _Complex casinl(long double _Complex z) { return of_dl(casin(to_dl(z))); }
long double _Complex catanl(long double _Complex z) { return of_dl(catan(to_dl(z))); }
long double _Complex ccosl(long double _Complex z) { return of_dl(ccos(to_dl(z))); }
long double _Complex csinl(long double _Complex z) { return of_dl(csin(to_dl(z))); }
long double _Complex ctanl(long double _Complex z) { return of_dl(ctan(to_dl(z))); }
long double _Complex cacoshl(long double _Complex z) { return of_dl(cacosh(to_dl(z))); }
long double _Complex casinhl(long double _Complex z) { return of_dl(casinh(to_dl(z))); }
long double _Complex catanhl(long double _Complex z) { return of_dl(catanh(to_dl(z))); }
long double _Complex ccoshl(long double _Complex z) { return of_dl(ccosh(to_dl(z))); }
long double _Complex csinhl(long double _Complex z) { return of_dl(csinh(to_dl(z))); }
long double _Complex ctanhl(long double _Complex z) { return of_dl(ctanh(to_dl(z))); }
long double _Complex cexpl(long double _Complex z) { return of_dl(cexp(to_dl(z))); }
long double _Complex clogl(long double _Complex z) { return of_dl(clog(to_dl(z))); }
long double _Complex csqrtl(long double _Complex z) { return of_dl(csqrt(to_dl(z))); }
long double _Complex cprojl(long double _Complex z) { return of_dl(cproj(to_dl(z))); }
long double _Complex cpowl(long double _Complex x, long double _Complex y) { return of_dl(cpow(to_dl(x), to_dl(y))); }

