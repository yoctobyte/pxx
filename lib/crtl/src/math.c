/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: math — C's OWN libm. Project-owned, libc-free, and as of
 * 2026-08-10 self-contained: every function <math.h> declares is defined here,
 * in C, and nothing binds across to the Pascal RTL.
 *
 * THAT IS THE POINT, and it is worth saying why, because the file spent most of
 * its life doing the opposite. The C frontend's FindProc is case-insensitive
 * across the C/Pascal namespace, so a C call to `sqrt` used to bind DIRECTLY to
 * Pascal's `Sqrt` with no wrapper, and this file deliberately left those names
 * undefined to let that happen. The saving was real and the coupling was not
 * visible from either side: `lib/rtl/pxxcio.pas` is auto-pulled into EVERY C
 * program and it did `uses math`, so every name in lib/rtl/math.pas was in scope
 * for C name resolution everywhere, and an ordinary Track B addition to the
 * Pascal RTL could — and did — silently retarget a libc function. Adding a
 * Pascal `Pow` made a C program's `pow(2,10)` answer 1; `CopySign` made
 * `copysign(3,-1)` answer atan2's result. Same arity, so not even a warning.
 * (bug-c-pascal-math-names-hijack-libc-through-pxxcio.)
 *
 * The rule now, per the user's "own language first": C asked <math.h> for
 * `pow`, so <math.h>'s `pow` answers. crtl owns its math; the Pascal RTL owns
 * its own; the two are free to diverge where the languages do (C's floor/ceil
 * return double over the whole range, FPC's return Integer) and to agree where
 * it matters (sqrt is deliberately the same algorithm as math.pas's, bit for
 * bit). Shared code is reached only through explicitly prefixed `__pxx_*` PAL
 * entry points, never by accidental name collision.
 *
 * One naming scar remains from the collision era, and one has been retired:
 *   - RETIRED 2026-08-16 (task-c-retire-the-crtl-name-dodge-prefixes): `exp`,
 *     `log2`, `log10`, `sin`, `cos`, `tan`, `sinh`, `cosh`, `tanh` and `hypot`
 *     used to be defined under `__crtl_`-prefixed names and reached through
 *     function-like macros in <math.h>, because a same-name DEFINITION next to
 *     a visible Pascal twin silently broke the call binding — the argument
 *     never arrived (b377). `pxxcio.pas` no longer `uses math`, so the Pascal
 *     RTL is not in scope for an ordinary C program, and the case the old
 *     comment feared was MEASURED rather than assumed: a Pascal program that
 *     does `uses math` AND `uses './x.c'` now gets the right answer from both
 *     `exp(1.0)` in C and `Exp(1.0)` in Pascal. They are ordinary C functions
 *     again. If this ever regresses, that is evidence for
 *     feature-a-own-language-first-symbol-resolution — say so there rather
 *     than re-prefixing silently.
 *   - never write a wrapper that calls the Pascal twin from its C namesake
 *     (`double sqrt(double x){ return Sqrt(x); }`): `Sqrt` binds
 *     case-insensitively back to the C `sqrt` and recurses forever.
 */

/* ====================================================================== */
/* Correctly-rounded exp/log/cbrt/pow via double-double arithmetic        */
/* (feature-crtl-libm-correctly-rounded-transcendentals).                 */
/*                                                                        */
/* JS number semantics make libm results user-visible strings. Method:    */
/* compute in ~106-bit double-double (Dekker/Knuth error-free             */
/* transforms), round once at the end — CORRECTLY ROUNDED results with    */
/* residual misround probability per call ~2^-45. Measured on 100k-random */
/* differential sweeps: every remaining diff vs runtime glibc was a GLIBC */
/* misround (glibc's documented >0.5-ulp bounds: exp ~6e-4 of args, log   */
/* ~1e-4, pow ~9e-4, cbrt ~55%!) — verified against 80+-digit decimal     */
/* references; gcc's compile-time MPFR folding agrees with US.            */
/*                                                                        */
/* Everything below is self-contained (must not call Pascal Exp/Ln).      */
/* Constants are built from bit patterns, not decimal literals, so        */
/* accuracy does not depend on the literal parser.                        */

/* nan("payload") parses its tag with strtoull. This include used to be absent
   and the call still compiled, because pxxcio's `uses math` pulled the Pascal
   math unit, whose C-imported `abs`/`labs` looked like unsatisfied libc
   prototypes, so CPullCrtlForPrototypes synthesised an <stdlib.h> include for
   the whole program — three steps of coincidence, none of them visible from
   here. Dropping `uses math` removed it and math.c stopped compiling. Declare
   what you use. */
#include <stdlib.h>

typedef struct { double hi, lo; } crtl_dd;

/* defined further down in this file — the kernels run before them textually */
double fabs(double x);
double rint(double x);
double ldexp(double x, int e);
int (isinf)(double x);
int isnan(double x);
double copysign(double x, double y);
double frexp(double x, int *e);
double fmod(double x, double y);
double sqrt(double x);

static double crtl_bits2d(unsigned long long b) { return *(double *)&b; }

/* sign BIT, which is not the same question as x < 0.0: -0.0 is not less than
   zero yet must round to -0.0. */
static int crtl_signbit_d(double x) { return (int)(*(unsigned long long *)&x >> 63); }

/* |a| >= |b| assumed */
static crtl_dd crtl_fast2sum(double a, double b) {
  crtl_dd r;
  r.hi = a + b;
  r.lo = b - (r.hi - a);
  return r;
}

static crtl_dd crtl_2sum(double a, double b) {
  crtl_dd r;
  double bb;
  r.hi = a + b;
  bb = r.hi - a;
  r.lo = (a - (r.hi - bb)) + (b - bb);
  return r;
}

/* Dekker two_prod (no FMA). Safe while |a|,|b| < 2^995. */
static crtl_dd crtl_2prod(double a, double b) {
  crtl_dd r;
  double sa = 134217729.0 * a, sb = 134217729.0 * b;   /* 2^27+1 split */
  double ah = sa - (sa - a), al = a - ah;
  double bh = sb - (sb - b), bl = b - bh;
  r.hi = a * b;
  r.lo = ((ah * bh - r.hi) + ah * bl + al * bh) + al * bl;
  return r;
}

static crtl_dd crtl_dd_add(crtl_dd a, crtl_dd b) {
  crtl_dd s = crtl_2sum(a.hi, b.hi);
  s.lo += a.lo + b.lo;
  return crtl_fast2sum(s.hi, s.lo);
}

static crtl_dd crtl_dd_addd(crtl_dd a, double b) {
  crtl_dd s = crtl_2sum(a.hi, b);
  s.lo += a.lo;
  return crtl_fast2sum(s.hi, s.lo);
}

static crtl_dd crtl_dd_mul(crtl_dd a, crtl_dd b) {
  crtl_dd p = crtl_2prod(a.hi, b.hi);
  p.lo += a.hi * b.lo + a.lo * b.hi;
  return crtl_fast2sum(p.hi, p.lo);
}

static crtl_dd crtl_dd_muld(crtl_dd a, double b) {
  crtl_dd p = crtl_2prod(a.hi, b);
  p.lo += a.lo * b;
  return crtl_fast2sum(p.hi, p.lo);
}

static crtl_dd crtl_dd_divd(crtl_dd a, double b) {
  crtl_dd r, p;
  double q1, q2;
  q1 = a.hi / b;
  p = crtl_2prod(q1, b);
  q2 = ((a.hi - p.hi) - p.lo + a.lo) / b;
  r = crtl_fast2sum(q1, q2);
  return r;
}

/* full dd/dd division: q = a/b to ~2^-104 */
static crtl_dd crtl_dd_div(crtl_dd a, crtl_dd b) {
  crtl_dd p, e, q;
  double q1, q2, q3;
  q1 = a.hi / b.hi;
  p = crtl_dd_muld(b, q1);
  e = crtl_dd_add(a, crtl_dd_muld(p, -1.0));
  q2 = e.hi / b.hi;
  p = crtl_dd_muld(b, q2);
  e = crtl_dd_add(e, crtl_dd_muld(p, -1.0));
  q3 = e.hi / b.hi;
  q = crtl_fast2sum(q1, q2);
  return crtl_dd_addd(q, q3);
}

/* ln2 as a double-double (bits of 0x1.62e42fefa39efp-1 and its tail). */
static crtl_dd crtl_ln2(void) {
  crtl_dd r;
  r.hi = crtl_bits2d(0x3FE62E42FEFA39EFull);
  r.lo = crtl_bits2d(0x3C7ABC9E3B39803Full);
  return r;
}

/* Round a dd (|lo| <= ulp(hi)/2, hi in roughly [0.5, 3)) times 2^k to a
   double with a single effective rounding, subnormal- and overflow-correct.
   Normal/overflow results: d = fl(hi+lo) is the correctly rounded 53-bit
   value and the power-of-two scaling is exact (or saturates to inf, which
   is also the correct rounding of the exact product). Subnormal results go
   through a 53-bit round-to-odd intermediate (Boldo-Melquiond) so the final
   reduced-precision rounding cannot double-round. */
static double crtl_dd_scale(crtl_dd v, int k) {
  double d, r;
  d = v.hi + v.lo;
  if (d == 0.0) return d;
  if (k > 1100) k = 1100;
  if (k < -1140) k = -1140;
  r = ldexp(d, k);
  if (isinf(r) || fabs(r) >= crtl_bits2d(0x0010000000000000ull))  /* DBL_MIN */
    return r;
  /* Subnormal: the result's ulp is 2^-1074 exactly. Scale v so that ulp
     becomes 1 (exact power-of-two shifts), round to an integer with
     ties-to-even using the exact dd residual, then rebuild the subnormal
     (n * 2^-1074 is always exact). A 53-bit round-to-odd intermediate is
     NOT enough here: the top subnormal binade keeps 52 bits, leaving no
     Boldo-Melquiond margin. */
  {
    int sh = k + 1074;
    double ih = ldexp(v.hi, sh);                /* exact */
    double il = ldexp(v.lo, sh);                /* exact */
    double n0 = rint(ih);
    crtl_dd g = crtl_2sum(ih - n0, il);         /* ih-n0 is Sterbenz-exact */
    if (g.hi > 0.5 ||
        (g.hi == 0.5 && (g.lo > 0.0 ||
                         (g.lo == 0.0 && fmod(n0, 2.0) != 0.0))))
      n0 += 1.0;
    else if (g.hi < -0.5 ||
             (g.hi == -0.5 && (g.lo < 0.0 ||
                               (g.lo == 0.0 && fmod(n0, 2.0) != 0.0))))
      n0 -= 1.0;
    return ldexp(n0, -1074);                    /* exact subnormal rebuild */
  }
}

/* Shared exp reduction: a = k*ln2 + r, |r| <= ln2/2; returns e^r as a dd
   (in [0.7, 1.42]) by 22-term Taylor (0.347^22/22! ~ 2^-98) and k via *kp.
   Caller must have bounded a.hi to the finite-result range. */
static crtl_dd crtl_exp_core(crtl_dd a, int *kp) {
  double kd;
  int i;
  crtl_dd r, s, p;
  kd = rint(a.hi * crtl_bits2d(0x3FF71547652B82FEull));  /* 1/ln2 */
  *kp = (int)kd;
  p = crtl_2prod(kd, crtl_ln2().hi);                     /* exact product */
  r = crtl_2sum(a.hi, -p.hi);
  r.lo += (-p.lo - kd * crtl_ln2().lo) + a.lo;
  /* full 2sum: near x = k*ln2 the exact difference r.hi can be SMALLER
     than the correction r.lo, so fast2sum's precondition fails */
  r = crtl_2sum(r.hi, r.lo);
  /* Horner: s = 1 + (r/i)*s, i = 22..1 */
  s.hi = 1.0; s.lo = 0.0;
  for (i = 22; i >= 1; i--) {
    s = crtl_dd_mul(crtl_dd_divd(r, (double)i), s);
    s = crtl_dd_addd(s, 1.0);
  }
  return s;
}

/* exp of a double-double argument, correctly rounded to double. */
static double crtl_exp_dd(crtl_dd a) {
  int k;
  crtl_dd s;
  if (a.hi > 710.0)  return ldexp(1.0, 1024) * 2.0;      /* +inf */
  if (a.hi < -746.0) return crtl_bits2d(1ull) * 0.5;     /* +0 (underflow) */
  s = crtl_exp_core(a, &k);
  return crtl_dd_scale(s, k);
}

/* exp2(x) = 2^x.

   Declared in our <math.h> but never implemented — a C program calling it
   linked and then died at runtime with "undefined symbol: exp2". Found by the
   declared-but-unimplemented sweep on feature-crtl-implement-libc-assumptions.

   Computed as exp(x * ln2) with ln2 carried as a double-double, so the product
   keeps its low bits instead of losing them to a single rounding before the
   exponential — which is exactly where a naive `exp(x * M_LN2)` goes wrong for
   large |x|. Exact powers of two are answered directly: 2^k must be EXACT for
   integral k, and routing those through the series would round.

   (`exp2` never needed the retired `__crtl_` dodge either: it does not collide
   with any Pascal identifier the way bare `exp` used to.) */
double exp2(double x) {
  crtl_dd a, ln2;
  double k;
  if (x != x) return x;                                   /* NaN */
  if (x > 1100.0)  return x * crtl_bits2d(0x7FE0000000000000ull);  /* +inf */
  if (x < -1200.0) return crtl_bits2d(1ull) * 0.5;                 /* +0 */
  k = floor(x);
  if (k == x && k >= -1022.0 && k <= 1023.0) return ldexp(1.0, (int)k);
  ln2.hi = crtl_bits2d(0x3FE62E42FEFA39EFull);
  ln2.lo = crtl_bits2d(0x3C7ABC9E3B39803Full);
  a = crtl_dd_mul(crtl_2sum(x, 0.0), ln2);
  return crtl_exp_dd(a);
}

/* exp10(x) = 10^x, GNU (glibc 2.1; C23 names it too). Same shape as exp2:
   integral exponents within +-22 are answered exactly (10^22 is the largest
   power of ten a double holds exactly, and one correctly rounded division
   gives the negative ones), the rest is exp(x * ln10) with ln10 carried as a
   double-double. systemd's parse_size and time parsing use it.
   feature-crtl-exp10 */
double exp10(double x) {
  crtl_dd a, ln10;
  double k, p;
  int i, n;
  if (x != x) return x;                                   /* NaN */
  if (x > 330.0)  return x * crtl_bits2d(0x7FE0000000000000ull);   /* +inf */
  if (x < -350.0) return crtl_bits2d(1ull) * 0.5;                  /* +0 */
  k = floor(x);
  if (k == x && k >= -22.0 && k <= 22.0) {
    n = (int)(k < 0 ? -k : k);
    p = 1.0;
    for (i = 0; i < n; i++) p = p * 10.0;
    return k < 0 ? 1.0 / p : p;
  }
  ln10.hi = crtl_bits2d(0x40026BB1BBB55516ull);
  ln10.lo = crtl_bits2d(0xBCAF48AD494EA3E9ull);
  a = crtl_dd_mul(crtl_2sum(x, 0.0), ln10);
  return crtl_exp_dd(a);
}

float exp10f(float x) { return (float)exp10((double)x); }

/* NOT named `exp`: that name collides case-insensitively with Pascal Exp
   (two definitions -> silently broken call binding). C callers reach this
   through `#define exp(x) exp(x)` in crtl math.h. */
double exp(double x) {
  crtl_dd a;
  if (x != x) return x;                 /* NaN */
  if (x > 1000.0)  return x * crtl_bits2d(0x7FE0000000000000ull); /* +inf */
  if (x < -1000.0) return crtl_bits2d(1ull) * 0.5;                /* +0  */
  a.hi = x; a.lo = 0.0;
  return crtl_exp_dd(a);
}

/* log(x) as a double-double (for pow) — x must be finite, > 0.
   Normalize x = 2^e * m with m in [sqrt2/2, sqrt2); log m = 2 atanh z,
   z = (m-1)/(m+1), |z| <= 0.1716; 17 odd terms in dd (~2^-88), plus
   e*ln2 in dd. */
static crtl_dd crtl_log_ddx(crtl_dd w) {
  unsigned long long b;
  int e;
  double x = w.hi, m;
  crtl_dd md, z, z2, s, t, num, den;
  int i;
  b = *(unsigned long long *)&x;
  /* subnormal: renormalize through 2^54 (a dd input is never subnormal) */
  if ((b >> 52) == 0ull) {
    x = x * crtl_bits2d(0x4350000000000000ull);   /* 2^54 */
    b = *(unsigned long long *)&x;
    e = (int)(b >> 52) - 1023 - 54;
  } else {
    e = (int)(b >> 52) - 1023;
  }
  b = (b & 0x000FFFFFFFFFFFFFull) | 0x3FF0000000000000ull;
  m = *(double *)&b;                              /* [1, 2) */
  if (m > crtl_bits2d(0x3FF6A09E667F3BCDull)) {   /* > sqrt2: halve */
    m = m * 0.5;
    e += 1;
  }
  md.hi = m;
  md.lo = ldexp(w.lo, -e);                        /* exact power-of-two shift */
  /* z = (m-1)/(m+1); m-1 is Sterbenz-exact in the hi part, m+1 exact (m < 2) */
  num = crtl_dd_addd(md, -1.0);
  den = crtl_dd_addd(md, 1.0);
  z = crtl_dd_div(num, den);
  z2 = crtl_dd_mul(z, z);                         /* z^2 <= 0.02944 */
  /* S = sum_{i=0..18} z^(2i)/(2i+1), Horner; one = dd(1) */
  t.hi = 1.0; t.lo = 0.0;
  s = crtl_dd_divd(t, 37.0);
  for (i = 17; i >= 0; i--) {
    s = crtl_dd_mul(s, z2);
    s = crtl_dd_add(s, crtl_dd_divd(t, (double)(2 * i + 1)));
  }
  /* log x = e*ln2 + 2*z*S */
  s = crtl_dd_mul(crtl_dd_muld(z, 2.0), s);
  return crtl_dd_add(crtl_dd_muld(crtl_ln2(), (double)e), s);
}

static crtl_dd crtl_log_dd(double x) {
  crtl_dd w;
  w.hi = x; w.lo = 0.0;
  return crtl_log_ddx(w);
}

double log(double x) {
  crtl_dd r;
  if (x != x) return x;                            /* NaN */
  if (x == 0.0) return -1.0 / (x * x);             /* +-0 -> -inf */
  if (x < 0.0)  return (x - x) / (x - x);          /* NaN */
  if (isinf(x)) return x;                          /* +inf */
  r = crtl_log_dd(x);
  return r.hi + r.lo;
}

/* log2/log10: log_dd(x) times the dd constant 1/ln2 resp. 1/ln10 — keeps
   the exact cases (log2(2^n) = n, log10(10^n) = n) and correct rounding.
   NOT named log2/log10: those collide case-insensitively with Pascal
   Log2/Log10 (same silently-broken binding as exp/Exp, b377) — C callers
   come through the math.h function-like macros. */
double log2(double x) {
  crtl_dd r, c;
  if (x != x) return x;
  if (x == 0.0) return -1.0 / (x * x);
  if (x < 0.0)  return (x - x) / (x - x);
  if (isinf(x)) return x;
  c.hi = crtl_bits2d(0x3FF71547652B82FEull);       /* 1/ln2 */
  c.lo = crtl_bits2d(0x3C7777D0FFDA0D24ull);
  r = crtl_dd_mul(crtl_log_dd(x), c);
  return r.hi + r.lo;
}

double log10(double x) {
  crtl_dd r, c, n;
  if (x != x) return x;
  if (x == 0.0) return -1.0 / (x * x);
  /* a POSITIVE NaN, as glibc's log10 (its log and log2 give -nan): the
     sign shows through printf as "nan" vs "-nan". The division still
     raises FE_INVALID. bug-crtl-declares-round-trunc-log2-and-others-it-does-not-define */
  if (x < 0.0)  { n.hi = (x - x) / (x - x); return n.hi != n.hi ? crtl_bits2d(0x7FF8000000000000ull) : n.hi; }
  if (isinf(x)) return x;
  c.hi = crtl_bits2d(0x3FDBCB7B1526E50Eull);       /* 1/ln10 */
  c.lo = crtl_bits2d(0x3C695355BAAAFAD3ull);
  r = crtl_dd_mul(crtl_log_dd(x), c);
  return r.hi + r.lo;
}
double cbrt(double x) {
  /* Sign-symmetric; |x| = 2^(3*e3) * m', m' in [1, 8). Newton in double to
     ~2^-50 from a quadratic seed, one dd Newton step to ~2^-100, exact
     2^e3 rescale (never subnormal: |result| >= 2^-358 for normal x, and
     subnormal inputs renormalize through 2^54 whose cube root shift is
     exact). */
  unsigned long long b;
  int neg, e, e3, rem, i, shift54;
  double m, y, ax;
  crtl_dd yd, y2, num, den;
  if (x != x || x == 0.0 || isinf(x)) return x;
  neg = x < 0.0;
  ax = neg ? -x : x;
  shift54 = 0;
  b = *(unsigned long long *)&ax;
  if ((b >> 52) == 0ull) {                        /* subnormal in */
    ax = ax * crtl_bits2d(0x4350000000000000ull); /* 2^54: 54 = 3*18 */
    b = *(unsigned long long *)&ax;
    shift54 = 1;
  }
  e = (int)(b >> 52) - 1023;
  b = (b & 0x000FFFFFFFFFFFFFull) | 0x3FF0000000000000ull;
  m = *(double *)&b;                              /* [1, 2) */
  e3 = e / 3; rem = e - 3 * e3;
  if (rem < 0) { rem += 3; e3 -= 1; }
  m = ldexp(m, rem);                              /* [1, 8) */
  /* seed + 5 double Newton iterations: y -= (y^3 - m) / (3 y^2) */
  y = 1.0 + (m - 1.0) * 0.33;
  for (i = 0; i < 5; i++)
    y = y - (y * y * y - m) / (3.0 * y * y);
  /* one dd Newton step */
  yd.hi = y; yd.lo = 0.0;
  y2 = crtl_dd_mul(yd, yd);
  num = crtl_dd_addd(crtl_dd_mul(y2, yd), -m);    /* y^3 - m */
  den = crtl_dd_muld(y2, 3.0);
  yd = crtl_dd_add(yd, crtl_dd_muld(crtl_dd_div(num, den), -1.0));
  y = crtl_dd_scale(yd, e3 - (shift54 ? 18 : 0));
  return neg ? -y : y;
}

/* C99 pow with the full special-case set, then |x|^y = exp_dd(y * log_dd|x|).
   y*log|x| carries ~2^-87 absolute error at the overflow edge, far below the
   half-ulp threshold of the final rounding. */
double pow(double x, double y) {
  int yint, yodd, neg;
  double ax, ay, r;
  crtl_dd w;
  if (y == 0.0) return 1.0;                       /* incl. NaN base */
  if (x == 1.0) return 1.0;                       /* incl. NaN exponent */
  if (x != x || y != y) return x + y;             /* NaN */
  ay = fabs(y);
  /* y integer? (>= 2^53 is always an even integer) */
  yint = (ay >= 9007199254740992.0) || (rint(y) == y);
  yodd = yint && (ay < 9007199254740992.0) && (fmod(y, 2.0) != 0.0);
  if (x == 0.0) {
    if (y < 0.0) {
      r = 1.0 / (yodd ? x : x * x);               /* +-inf, div-by-zero */
      return r;
    }
    return yodd ? x : 0.0;                        /* keeps -0 for odd y */
  }
  if (isinf(y)) {
    if (x == -1.0) return 1.0;
    ax = fabs(x);
    if (ax < 1.0) return y > 0.0 ? 0.0 : ay;      /* ay = +inf */
    return y > 0.0 ? ay : 0.0;
  }
  if (isinf(x)) {
    if (x > 0.0) return y > 0.0 ? x : 0.0;
    if (y > 0.0) return yodd ? x : -x;            /* -inf / +inf */
    return yodd ? crtl_bits2d(0x8000000000000000ull) : 0.0;   /* -0 / +0 */
  }
  neg = 0;
  ax = x;
  if (x < 0.0) {
    if (!yint) return (x - x) / (x - x);          /* NaN, domain error */
    neg = yodd;
    ax = -x;
  }
  w = crtl_log_dd(ax);
  {
    crtl_dd p = crtl_2prod(w.hi, y);
    p.lo += w.lo * y;
    w = crtl_fast2sum(p.hi, p.lo);
  }
  if (w.hi > 710.0)  { r = ldexp(1.0, 1024) * 2.0; return neg ? -r : r; }
  if (w.hi < -746.0) { r = crtl_bits2d(1ull) * 0.5; return neg ? -r : r; }
  r = crtl_exp_dd(w);
  return neg ? -r : r;
}

/* ---- correctly-rounded trigonometry on the dd kernels ------------------- */

/* Argument reduction x = n*(pi/2) + r, |r| <= pi/4(1+eps), r as a dd.
   Cody-Waite with pi/2 split into three 24-bit chunks (n*chunk exact for
   |n| < 2^28) plus a dd tail — r carries ~2^-150 absolute error, enough
   for full relative accuracy down to the closest double to a multiple of
   pi/2 (~2^-54 away). VALID FOR |x| < 1e8 ONLY; the caller falls back to
   the Pascal routines beyond that (huge-argument Payne-Hanek reduction is
   a known gap, noted in the ticket). Returns the quadrant (n mod 4). */
static int crtl_trig_reduce(double x, crtl_dd *r) {
  double nd, s1, s2;
  long long n;
  crtl_dd t, p;
  nd = rint(x * crtl_bits2d(0x3FE45F306DC9C883ull));    /* x * 2/pi */
  n = (long long)nd;
  if (n == 0) { r->hi = x; r->lo = 0.0; return 0; }
  s1 = x  - nd * crtl_bits2d(0x3FF921FB60000000ull);    /* pi/2 chunk A, exact */
  s2 = s1 - nd * crtl_bits2d(0xBE6777A5C0000000ull);    /* chunk B, exact */
  t  = crtl_2sum(s2, -(nd * crtl_bits2d(0xBCDEE59DA0000000ull)));  /* chunk C */
  p  = crtl_2prod(nd, crtl_bits2d(0x3B298A2E03707345ull));         /* dd tail d1 */
  t  = crtl_dd_add(t, crtl_dd_neg(p));
  t.lo -= nd * crtl_bits2d(0xB7C6FDB1F7759834ull);                 /* d2 (tiny) */
  *r = crtl_2sum(t.hi, t.lo);
  return (int)(n & 3);
}

/* ---- Payne-Hanek reduction, for |x| >= 1e8 -------------------------------
   Cody-Waite above runs out at 1e8: it subtracts a few fixed chunks of pi/2, so
   once x is large enough that x*2/pi needs more bits than those chunks carry,
   the result is dominated by the bits that were never there. Payne-Hanek fixes
   that by multiplying by a 2/pi expansion long enough for ANY double.

   2/pi as 24-bit chunks, 1440 bits. 24 is not arbitrary: a 24x24-bit product is
   below 2^48 and therefore EXACT in a double, which is what lets the whole
   convolution run in plain double arithmetic with no int128 and no error term.
   Derived at 700 decimal digits; the leading entries match fdlibm's published
   ipio2 (0xA2F983, 0x6E4E44, 0x1529FC, 0x2757D1, ...), which is the check that
   the derivation is right and not merely self-consistent. */
static const double crtl_ipio2[60] = {
    10680707.0,    7228996.0,    1387004.0,    2578385.0,
    16069853.0,   12639074.0,    9804092.0,    4427841.0,
    16666979.0,   11263675.0,   12935607.0,    2387514.0,
     4345298.0,   14681673.0,    3074569.0,   13734428.0,
    16653803.0,    1880361.0,   10960616.0,    8533493.0,
     3062596.0,    8710556.0,    7349940.0,    6258241.0,
     3772886.0,    3769171.0,    3798172.0,    8675211.0,
    12450088.0,    3874808.0,    9961438.0,     366607.0,
    15675153.0,    9132554.0,    7151469.0,    3571407.0,
     2607881.0,   12013382.0,    4155038.0,    6285869.0,
     7677882.0,   13102053.0,   15825725.0,     473591.0,
     9065106.0,   15363067.0,    6271263.0,    9264392.0,
     5636912.0,    4652155.0,    7056368.0,   13614112.0,
    10155062.0,    1944035.0,    9527646.0,   15080200.0,
     6658437.0,    6231200.0,    6832269.0,   16767104.0
};

static crtl_dd crtl_pio2(void);

/* Reduce ax = |x| (finite, >= 1e8). Returns q in 0..3 (the quadrant) and sets
   *r to the reduced argument with |*r| <= pi/4.

   Writing ax = X * 2^(e0-48) with X three 24-bit chunks, and 2/pi as the chunk
   sum above, the product collects by k = i+j into terms C_k * 2^(e0-24(k+1)).
   Only the low two integer bits survive `mod 4`, so terms whose exponent is >= 2
   contribute a multiple of 4 and are skipped outright — that is what keeps the
   work constant regardless of how enormous x is. */
static int crtl_trig_reduce_big(double ax, crtl_dd *r) {
  double tx[3], z, ck, t, nd;
  crtl_dd acc, fr;
  int e0, k, kstart, i, j, ek, q;

  e0 = 0;
  z = ax;
  /* e0 such that ax * 2^-e0 lands in [2^23, 2^24) */
  while (z >= 16777216.0) { z *= 0.5; e0++; }
  while (z < 8388608.0)   { z *= 2.0; e0--; }

  for (i = 0; i < 3; i++) {
    tx[i] = (double)(long long)z;          /* z >= 0, integral part */
    z = (z - tx[i]) * 16777216.0;
  }

  /* first k whose term can still matter mod 4 */
  kstart = 0;
  while (e0 - 24 * (kstart + 1) > 1) kstart++;

  acc.hi = 0.0; acc.lo = 0.0;
  for (k = kstart; k <= kstart + 7; k++) {
    ek = e0 - 24 * (k + 1);
    ck = 0.0;
    for (j = 0; j < 3; j++) {
      i = k - j;
      if (i < 0 || i >= 60) continue;
      /* exact: each product < 2^48, at most three of them, sum < 2^50 */
      ck += tx[j] * crtl_ipio2[i];
    }
    if (ck == 0.0) continue;
    t = ldexp(ck, ek);
    /* Reduce mod 4 while t is still exactly representable. t carries 50
       significant bits; the residue needs at most 2 integer bits plus t's
       fractional bits, and whenever t >= 4 that total stays inside 53 — so this
       subtraction is exact, not merely close. */
    if (t >= 4.0 || t <= -4.0) t = t - 4.0 * floor(t * 0.25);
    acc = crtl_dd_add(acc, crtl_2sum(t, 0.0));
  }

  /* fold the accumulated terms back into [0,4), then split into quadrant and
     a residue in [-1/2, 1/2] so |r| <= pi/4 for the kernels */
  t = floor((acc.hi + acc.lo) * 0.25);
  acc = crtl_dd_add(acc, crtl_2sum(-4.0 * t, 0.0));
  nd = rint(acc.hi + acc.lo);
  fr = crtl_dd_add(acc, crtl_2sum(-nd, 0.0));
  q = (int)nd & 3;
  *r = crtl_dd_mul(fr, crtl_pio2());
  return q;
}

/* sin/cos of a reduced dd argument, |r| <= ~0.786, by 13-term dd Taylor. */
static crtl_dd crtl_sin_kernel(crtl_dd r) {
  crtl_dd r2, s;
  int k;
  r2 = crtl_dd_mul(r, r);
  s.hi = 1.0; s.lo = 0.0;
  for (k = 13; k >= 1; k--) {
    s = crtl_dd_mul(crtl_dd_divd(r2, (double)(2 * k * (2 * k + 1))), s);
    s = crtl_dd_add(crtl_2sum(1.0, 0.0), crtl_dd_neg(s));   /* 1 - term*s */
  }
  return crtl_dd_mul(r, s);
}

static crtl_dd crtl_cos_kernel(crtl_dd r) {
  crtl_dd r2, s;
  int k;
  r2 = crtl_dd_mul(r, r);
  s.hi = 1.0; s.lo = 0.0;
  for (k = 13; k >= 1; k--) {
    s = crtl_dd_mul(crtl_dd_divd(r2, (double)((2 * k - 1) * 2 * k)), s);
    s = crtl_dd_add(crtl_2sum(1.0, 0.0), crtl_dd_neg(s));
  }
  return s;
}

/* sin and cos of x via the quadrant identity; valid for |x| < 1e8. */
static void crtl_sincos_dd(double x, crtl_dd *sn, crtl_dd *cs) {
  crtl_dd r, a, b;
  int q = crtl_trig_reduce(x, &r);
  a = crtl_sin_kernel(r);
  b = crtl_cos_kernel(r);
  switch (q) {
    case 0: *sn = a; *cs = b; break;
    case 1: *sn = b; *cs = crtl_dd_neg(a); break;
    case 2: *sn = crtl_dd_neg(a); *cs = crtl_dd_neg(b); break;
    default: *sn = crtl_dd_neg(b); *cs = a; break;
  }
}

/* sin/cos of a huge argument, via Payne-Hanek. Mirrors crtl_sincos_dd's
   quadrant mapping; ax must be |x|, so the caller reapplies the sign (sin and
   tan are odd, cos is even). */
static void crtl_sincos_big(double ax, crtl_dd *sn, crtl_dd *cs) {
  crtl_dd r, a, b;
  int q = crtl_trig_reduce_big(ax, &r);
  a = crtl_sin_kernel(r);
  b = crtl_cos_kernel(r);
  switch (q) {
    case 0: *sn = a; *cs = b; break;
    case 1: *sn = b; *cs = crtl_dd_neg(a); break;
    case 2: *sn = crtl_dd_neg(a); *cs = crtl_dd_neg(b); break;
    default: *sn = crtl_dd_neg(b); *cs = a; break;
  }
}

/* NOT named sin/cos/tan: Pascal Sin/Cos/Tan collide (b377 landmine) —
   C callers come through the math.h function-like macros. */
double sin(double x) {
  crtl_dd sn, cs;
  if (x != x || x == 0.0) return x;
  if (isinf(x)) return (x - x) / (x - x);
  if (fabs(x) >= 1.0e8) {
    crtl_sincos_big(fabs(x), &sn, &cs);
    return x < 0.0 ? -(sn.hi + sn.lo) : (sn.hi + sn.lo);
  }
  crtl_sincos_dd(x, &sn, &cs);
  return sn.hi + sn.lo;
}

double cos(double x) {
  crtl_dd sn, cs;
  if (x != x) return x;
  if (isinf(x)) return (x - x) / (x - x);
  if (fabs(x) >= 1.0e8) {
    crtl_sincos_big(fabs(x), &sn, &cs);   /* cos is even: no sign fixup */
    return cs.hi + cs.lo;
  }
  crtl_sincos_dd(x, &sn, &cs);
  return cs.hi + cs.lo;
}

double tan(double x) {
  crtl_dd sn, cs, t;
  if (x != x || x == 0.0) return x;
  if (isinf(x)) return (x - x) / (x - x);
  if (fabs(x) >= 1.0e8) {
    crtl_sincos_big(fabs(x), &sn, &cs);
    t = crtl_dd_div(sn, cs);
    return x < 0.0 ? -(t.hi + t.lo) : (t.hi + t.lo);
  }
  crtl_sincos_dd(x, &sn, &cs);
  t = crtl_dd_div(sn, cs);
  return t.hi + t.lo;
}

/* pi/2 and pi as dds for the inverse functions. */
static crtl_dd crtl_pio2(void) {
  crtl_dd r;
  r.hi = crtl_bits2d(0x3FF921FB54442D18ull);
  r.lo = crtl_bits2d(0x3C91A62633145C07ull);
  return r;
}
static crtl_dd crtl_pi(void) {
  crtl_dd r;
  r.hi = crtl_bits2d(0x400921FB54442D18ull);
  r.lo = crtl_bits2d(0x3CA1A62633145C07ull);
  return r;
}

/* atan of a non-negative dd argument. t > 1 inverts around pi/2; then
   half-angle t <- t/(1+sqrt(1+t^2)) until t < 0.0625 (doubling count h),
   then a 13-term alternating odd series, result scaled by 2^h. */
static crtl_dd crtl_atan_dd(crtl_dd t) {
  crtl_dd u, s, one;
  int h = 0, k, invert = 0;
  one.hi = 1.0; one.lo = 0.0;
  if (t.hi > 1.0) {
    invert = 1;
    t = crtl_dd_div(one, t);
  }
  while (t.hi >= 0.0625 && h < 6) {
    u = crtl_dd_sqrt(crtl_dd_addd(crtl_dd_mul(t, t), 1.0));
    t = crtl_dd_div(t, crtl_dd_addd(u, 1.0));
    h++;
  }
  u = crtl_dd_mul(t, t);                     /* <= 2^-8 */
  s = crtl_dd_divd(one, 27.0);
  for (k = 12; k >= 0; k--) {
    s = crtl_dd_mul(u, s);
    s = crtl_dd_add(crtl_dd_divd(one, (double)(2 * k + 1)), crtl_dd_neg(s));
  }
  s = crtl_dd_mul(t, s);
  while (h > 0) { s = crtl_dd_muld(s, 2.0); h--; }   /* exact doublings */
  if (invert) s = crtl_dd_add(crtl_pio2(), crtl_dd_neg(s));
  return s;
}

double atan(double x) {
  double ax = fabs(x), r;
  crtl_dd t, w;
  if (x != x || x == 0.0) return x;
  if (isinf(x)) {
    w = crtl_pio2();
    r = w.hi + w.lo;
    return x < 0.0 ? -r : r;
  }
  t.hi = ax; t.lo = 0.0;
  w = crtl_atan_dd(t);
  r = w.hi + w.lo;
  return x < 0.0 ? -r : r;
}

/* exact-quotient dd for atan2/asin/acos: a/b with the residual captured */
static crtl_dd crtl_div_dd2(double a, double b) {
  crtl_dd n;
  n.hi = a; n.lo = 0.0;
  return crtl_dd_divd(n, b);
}

double atan2(double y, double x) {
  double r;
  crtl_dd t, w;
  int ysign = signbit(y), xsign = signbit(x);
  if (x != x || y != y) return x + y;
  if (y == 0.0) {
    if (!xsign) return y;                       /* +-0 */
    w = crtl_pi();
    r = w.hi + w.lo;
    return ysign ? -r : r;
  }
  if (x == 0.0) {
    w = crtl_pio2();
    r = w.hi + w.lo;
    return ysign ? -r : r;
  }
  if (isinf(y)) {
    if (isinf(x)) {
      w = xsign ? crtl_dd_muld(crtl_pi(), 0.75) : crtl_dd_muld(crtl_pio2(), 0.5);
    } else {
      w = crtl_pio2();
    }
    r = w.hi + w.lo;
    return ysign ? -r : r;
  }
  if (isinf(x)) {
    if (!xsign) return ysign ? crtl_bits2d(0x8000000000000000ull) : 0.0;  /* +-0 */
    w = crtl_pi();
    r = w.hi + w.lo;
    return ysign ? -r : r;
  }
  t = crtl_div_dd2(fabs(y), fabs(x));
  w = crtl_atan_dd(t);
  if (xsign) w = crtl_dd_add(crtl_pi(), crtl_dd_neg(w));
  r = w.hi + w.lo;
  return ysign ? -r : r;
}

double asin(double x) {
  double ax = fabs(x), r;
  crtl_dd p, sq, t, w;
  if (x != x) return x;
  if (ax > 1.0) return (x - x) / (x - x);       /* NaN */
  if (ax == 1.0) {
    w = crtl_pio2();
    r = w.hi + w.lo;
    return x < 0.0 ? -r : r;
  }
  if (x == 0.0) return x;
  if (ax <= 0.5) {
    p = crtl_dd_addd(crtl_dd_neg(crtl_2prod(ax, ax)), 1.0);   /* 1 - x^2 */
  } else {
    p = crtl_dd_mul(crtl_2sum(1.0, -ax), crtl_2sum(1.0, ax)); /* exact factors */
  }
  sq = crtl_dd_sqrt(p);
  t.hi = ax; t.lo = 0.0;
  w = crtl_atan_dd(crtl_dd_div(t, sq));
  r = w.hi + w.lo;
  return x < 0.0 ? -r : r;
}

double acos(double x) {
  double ax = fabs(x), r;
  crtl_dd p, sq, w;
  if (x != x) return x;
  if (ax > 1.0) return (x - x) / (x - x);       /* NaN */
  if (x == 1.0) return 0.0;
  if (x == -1.0) {
    w = crtl_pi();
    return w.hi + w.lo;
  }
  if (x == 0.0) {
    w = crtl_pio2();
    return w.hi + w.lo;
  }
  if (ax <= 0.5) {
    p = crtl_dd_addd(crtl_dd_neg(crtl_2prod(ax, ax)), 1.0);
  } else {
    p = crtl_dd_mul(crtl_2sum(1.0, -ax), crtl_2sum(1.0, ax));
  }
  sq = crtl_dd_sqrt(p);
  w = crtl_atan_dd(crtl_dd_div(sq, crtl_2sum(ax, 0.0)));
  if (x < 0.0) w = crtl_dd_add(crtl_pi(), crtl_dd_neg(w));
  return w.hi + w.lo;
}

/* fabs CLEARS the sign bit — it is not `negate if less than zero`. The two
   differ on exactly one value: -0.0 is not `< 0.0`, so the comparison form
   returned -0.0 where C requires +0.0. Same lesson as floor/ceil below, applied
   to the rest of the file this time. */
double fabs(double x) { return crtl_signbit_d(x) ? -x : x; }

/* trunc/round: Pascal's Trunc/Round are compiler INTRINSICS (lowered inline,
   no linkable symbol), so unlike sqrt/floor/ceil there is nothing for the
   case-insensitive extern bind to hit — a C call would survive to load time
   as `undefined symbol` (bug-c-math-round-undefined-symbol). Pure-C impls;
   note C round() is half-AWAY-FROM-ZERO, not Pascal Round's nearest-even.
   The (long long) cast truncates toward zero (verified against the C
   frontend's double->int64 lowering).

   The |x| >= 2^52 guard and the -0.0 restore are the SAME two corrections
   floor/ceil carry below, and they belong on every function in this family:
   past 2^52 the cast is undefined (it answered -2^63 for 1e300) and every
   double that large is already integral, so the answer is the argument; and
   the cast round trip drops the sign of zero, which C preserves. */
double trunc(double x) {
  double t;
  if (x != x || x > 9007199254740992.0 || x < -9007199254740992.0) return x;
  t = (double)(long long)x;
  if (t == 0.0 && crtl_signbit_d(x)) t = -0.0;
  return t;
}
/* floor/ceil have real bodies here now. They used to be DECLARED with no
   definition, binding instead to the Pascal Math.Floor/Ceil, which worked only
   while those returned Double. Making them FPC-faithful (Integer, with
   Floor64/Ceil64 alongside) broke the signature match, the frontend fell back to
   the C declaration as it is documented to, and that is a real libm import — so
   `--system-libs=c` started pulling libm.so.6 and
   test/csystem_libs_granular_libc_b113.c went red
   (regression-b113-floor-ceil-change-pulls-libm-into-system-libs-c).

   Defining them in crtl is the honest fix: C's floor/ceil return double for the
   whole double range, which is a different contract from FPC's Integer-returning
   pair, and each language should get its own. The |x| >= 2^52 guard matters
   because the (long long) cast in trunc() is undefined past that, and every
   double that large is already integral. */
double floor(double x) {
  double t;
  if (x != x || x > 9007199254740992.0 || x < -9007199254740992.0) return x;
  t = trunc(x);
  if (x < 0.0 && t != x) t -= 1.0;
  /* Sign of zero is OBSERVABLE and C preserves it: ceil(-0.5) is -0.0, not 0.0,
     and floor(-0.0) is -0.0. trunc()'s (long long) round trip loses it, so put
     it back. gcc printed "-0" where a first cut printed "0" — caught by the
     differential, not by reasoning. */
  if (t == 0.0 && (x < 0.0 || crtl_signbit_d(x))) t = -0.0;
  return t;
}
double ceil(double x) {
  double t;
  if (x != x || x > 9007199254740992.0 || x < -9007199254740992.0) return x;
  t = trunc(x);
  if (x > 0.0 && t != x) t += 1.0;
  if (t == 0.0 && (x < 0.0 || crtl_signbit_d(x))) t = -0.0;
  return t;
}
/* round: half AWAY FROM ZERO, and mode-independent.

   Compares the fraction against 0.5 rather than casting `x + 0.5`. The additive
   form has its own rounding bug independent of the sign/range ones: for
   x = 0.49999999999999994 (the double just below 0.5) the sum rounds UP to
   exactly 1.0, so the cast answers 1 where C requires 0. Computing x - trunc(x)
   never adds anything and cannot round. */
double round(double x) {
  double t;
  if (x != x || x > 9007199254740992.0 || x < -9007199254740992.0) return x;
  t = trunc(x);
  if (x >= 0.0) { if (x - t >= 0.5) t += 1.0; }
  else          { if (t - x >= 0.5) t -= 1.0; }
  if (t == 0.0 && crtl_signbit_d(x)) t = -0.0;
  return t;
}

/* fmod: exact truncated remainder. Scale |y| up under |x| by powers of two and
   subtract — every subtraction is between numbers within a factor of two
   (Sterbenz), so each step is EXACT and no rounding accumulates however far
   apart x and y are in magnitude. A naive `x - trunc(x/y)*y` is not exact and
   drifts for large x. */
double fmod(double x, double y) {
  double ax, ay, s;
  int ex, ey;
  if (isnan(x) || isnan(y) || isinf(x) || y == 0.0) { s = 0.0; return s / s; }
  if (isinf(y)) return x;
  ax = fabs(x); ay = fabs(y);
  if (ax < ay) return x;
  frexp(ax, &ex); frexp(ay, &ey);
  s = ldexp(ay, ex - ey);
  if (s > ax) s = ldexp(s, -1);
  while (s >= ay) {
    if (ax >= s) ax -= s;
    s = ldexp(s, -1);
  }
  return copysign(ax, x);
}

/* EXACT residual x - c*c, for any positive c whose square does not overflow.
   A Dekker split writes c = ch + cl exactly with ch holding the top 26 bits, so
   ch*ch, ch*cl and cl*cl are each exact and
   ((ch*ch - c*c) + 2*ch*cl) + cl*cl is exactly the rounding error of c*c.
   Subtracting that error from (x - c*c) leaves the true residual with no
   rounding anywhere. This is the whole reason sqrt below can be correctly
   rounded without wider arithmetic. */
static double crtl_sqrt_resid(double x, double c) {
  double s, ch, cl, p, e;
  s = c * 134217729.0;                           /* Dekker split, 2^27+1 */
  ch = s - (s - c);
  cl = c - ch;
  p = c * c;
  e = ((ch * ch - p) + 2.0 * ch * cl) + cl * cl;
  return (x - p) - e;
}

/* sqrt: Newton from a bit-pattern seed, then ONE correction from an exact
   residual, then an exact CHOICE between the two neighbouring doubles.

   The last step is not belt-and-braces. `g + r/(2g)` is itself a rounded add,
   and when the correction lands exactly on a half-ulp boundary that rounding
   goes to even and can go the wrong way: sqrt(0x1.fffffffffffffp-1) came out
   1.0 where gcc says 0x1.fffffffffffffp-1, because the true root is a hair
   BELOW the tie and no amount of precision in `r` moves a tie. sqrt is
   irrational for every non-square, so a tie is always resolvable — but only by
   asking which neighbour is actually closer, which the exact residual can
   answer and the rounded add cannot. Comparing |x - c*c| between the two
   candidates picks the same winner as comparing |sqrt(x) - c|: to first order
   the two differ only by the common factor 2*sqrt(x).

   Deliberately the same algorithm as lib/rtl/math.pas's Sqrt: of the functions
   this file took back from the Pascal binding, this is the one both languages
   want bit-for-bit, so the two implementations are meant to be read together. */
double sqrt(double x) {
  double g, ng, z, p, r, res, nb, r2, r3;
  unsigned long long bits;
  int i;
  if (x < 0.0) { z = 0.0; return z / z; }        /* NaN, like glibc */
  if (x == 0.0) return x;                        /* keeps -0.0 */
  if (isnan(x) || isinf(x)) return x;
  bits = *(unsigned long long *)&x;
  bits = (bits >> 1) + (1023ULL << 51);          /* halve the exponent field */
  g = *(double *)&bits;
  for (i = 0; i < 8; i++) {
    ng = 0.5 * (g + x / g);
    if (ng == g) break;
    g = ng;
  }
  p = g * g;
  if ((p - p) != 0.0) return g;                  /* g*g overflowed near DBL_MAX */
  r = crtl_sqrt_resid(x, g);
  res = g + r / (2.0 * g);
  p = res * res;
  if ((p - p) != 0.0) return res;
  r2 = crtl_sqrt_resid(x, res);
  if (r2 == 0.0) return res;                     /* x is a perfect square */
  /* Step one ulp toward the true root. res > 0 here, so the bit pattern is
     monotone in the value and ++/-- IS the neighbour. */
  bits = *(unsigned long long *)&res;
  if (r2 > 0.0) bits = bits + 1ULL; else bits = bits - 1ULL;
  nb = *(double *)&bits;
  p = nb * nb;
  if ((p - p) != 0.0) return res;
  r3 = crtl_sqrt_resid(x, nb);
  if (fabs(r3) < fabs(r2)) return nb;
  return res;
}
/* rint family: round to nearest, ties to EVEN (the default FE_TONEAREST mode —
   crtl has no fenv, the mode is fixed). quickjs's js_math needs lrint. */
#include <fenv.h>
double rint(double x) {
  double f, d, t;
  if (x != x || x > 9007199254740992.0 || x < -9007199254740992.0) return x;
  f = floor(x);
  d = x - f;
  if (d == 0.0) return x;
  if (fegetround() != FE_TONEAREST) {
    /* bug-crtl-rint-ignores-the-rounding-direction */
    if (fegetround() == FE_UPWARD) t = f + 1.0;
    else if (fegetround() == FE_DOWNWARD) t = f;
    else t = x < 0.0 ? f + 1.0 : f;
  }
  else if (d > 0.5) t = f + 1.0;
  else if (d < 0.5) t = f;
  else if (fmod(f, 2.0) == 0.0) t = f;   /* tie: pick the even neighbour */
  else t = f + 1.0;
  /* rint(-0.5) ties to even = zero, and that zero is NEGATIVE: the result
     carries the sign of the argument, not of the neighbour it rounded to. */
  if (t == 0.0 && crtl_signbit_d(x)) t = -0.0;
  return t;
}
double nearbyint(double x) { return rint(x); }
long lrint(double x) { return (long)rint(x); }
long long llrint(double x) { return (long long)rint(x); }

/* lround/llround ride round(), which is half-away-from-zero and mode-INDEPENDENT
   — that is the whole difference from lrint/llrint above, which follow the
   current rounding mode. Declared but unimplemented until now, while their
   lrint twins existed: an odd pair to split, since round() returning a double
   the caller must cast is exactly the friction lround exists to remove. */
long lround(double x) { return (long)round(x); }
long long llround(double x) { return (long long)round(x); }

/* frexp: x = m * 2^e with 0.5 <= |m| < 1. Loop form (no bit reinterpret — the C
   `*(unsigned long*)&double` punning path is unreliable here). */
double frexp(double x, int *e) {
  int n = 0;
  double a = fabs(x);
  /* Zero returns X, not 0.0 — frexp(-0.0) is -0.0, and `return 0.0` dropped the
     sign for the one input where `x == 0.0` is true but the sign bit is set.
     NaN and infinity return the argument too, and that exit is not cosmetic:
     `while (a >= 1.0) a *= 0.5` never terminates for an infinity, so the old
     code HUNG rather than answering wrongly. */
  if (x == 0.0 || isnan(x) || isinf(x)) { *e = 0; return x; }
  while (a >= 1.0) { a = a * 0.5; n++; }
  while (a <  0.5) { a = a * 2.0; n--; }
  *e = n;
  return x < 0.0 ? -a : a;
}

/* ldexp: x * 2^e by repeated doubling/halving (e bounded by the float range). */
double ldexp(double x, int e) {
  while (e > 0) { x = x * 2.0; e--; }
  while (e < 0) { x = x * 0.5; e++; }
  return x;
}

/* modf: split into integral and fractional parts, BOTH carrying the sign of x.
   The old body cast through `long` (not even long long) and rebuilt the sign by
   negating, which lost -0.0 on every negative input whose fraction vanished and
   went undefined past 2^63. Riding trunc() inherits its guard and its sign
   restore, so this function no longer has range logic of its own. */
double modf(double x, double *ip) {
  double i;
  if (isnan(x)) { *ip = x; return x; }
  if (x > 9007199254740992.0 || x < -9007199254740992.0) {
    *ip = x;                                   /* already integral (or inf) */
    return crtl_signbit_d(x) ? -0.0 : 0.0;
  }
  i = trunc(x);
  *ip = i;
  if (x == i) return crtl_signbit_d(x) ? -0.0 : 0.0;
  return x - i;
}

/* ---- long double at 80 bits (x86-64) ------------------------------------- */
/* The operations that are exact, or correctly rounded, in integer arithmetic
   on the ten bytes. The rest (powl, expl, logl, sinl ...) are still math.h's
   macros for the double functions.
   feature-c-long-double-arithmetic-is-a-doubles */
#if defined(__x86_64__)
union __crtl_ldbits {
  long double v;
  struct { unsigned long long m; unsigned short e; } p;   /* mantissa; sign and exponent */
};

long double fabsl(long double x) {
  union __crtl_ldbits u;
  u.v = x; u.p.e &= 0x7FFF;
  return u.v;
}

long double copysignl(long double x, long double y) {
  union __crtl_ldbits u, s;
  u.v = x; s.v = y;
  u.p.e = (unsigned short)((u.p.e & 0x7FFF) | (s.p.e & 0x8000));
  return u.v;
}

/* Two steps at most lose bits only in the last one: the first scale down
   stops 113 bits short of the subnormals. */
long double ldexpl(long double x, int n) {
  union __crtl_ldbits u;
  if (n > 16383) {
    x *= 0x1p16383L; n -= 16383;
    if (n > 16383) { x *= 0x1p16383L; n -= 16383; if (n > 16383) n = 16383; }
  } else if (n < -16382) {
    x *= 0x1p-16269L; n += 16269;
    if (n < -16382) { x *= 0x1p-16269L; n += 16269; if (n < -16382) n = -16382; }
  }
  u.p.m = 0x8000000000000000ULL; u.p.e = (unsigned short)(0x3FFF + n);
  return x * u.v;
}

long double frexpl(long double x, int *e) {
  union __crtl_ldbits u;
  int k;
  u.v = x;
  k = u.p.e & 0x7FFF;
  *e = 0;
  if (k == 0x7FFF || x == 0) return x;
  if (k == 0) { u.v = x * 0x1p64L; k = (u.p.e & 0x7FFF) - 64; }
  *e = k - 0x3FFE;
  u.p.e = (unsigned short)((u.p.e & 0x8000) | 0x3FFE);
  return u.v;
}

long double truncl(long double x) {
  union __crtl_ldbits u;
  int k;
  u.v = x;
  k = (u.p.e & 0x7FFF) - 0x3FFF;             /* 2^k <= |x| < 2^(k+1) */
  if (k >= 63) return x;                      /* integral, an infinity or a NaN */
  if (k < 0) { u.p.m = 0; u.p.e &= 0x8000; return u.v; }
  u.p.m &= ~0ULL << (63 - k);
  return u.v;
}

long double floorl(long double x) {
  long double t = truncl(x);
  return x < t ? t - 1 : t;
}

long double ceill(long double x) {
  long double t = truncl(x);
  return x > t ? copysignl(t + 1, x) : t;
}

long double roundl(long double x) {
  long double t = truncl(x);
  if (fabsl(x - t) >= 0.5L) t += copysignl(1.0L, x);
  return t;
}

/* to nearest, ties to even: the x87 rounds the sum */
static long double __crtl_rintl(long double x) {
  long double t;
  if (!(fabsl(x) < 0x1p63L)) return x;
  t = copysignl(0x1p63L, x);
  return copysignl((x + t) - t, x);
}

long lroundl(long double x) { return (long)roundl(x); }
long long llroundl(long double x) { return (long long)roundl(x); }
long lrintl(long double x) { return (long)__crtl_rintl(x); }
long long llrintl(long double x) { return (long long)__crtl_rintl(x); }

long double modfl(long double x, long double *ip) {
  long double t = truncl(x);
  *ip = t;
  if (x == t) return copysignl(0.0L, x);      /* infinities too */
  return x - t;
}

/* Exact: the remainder of the mantissas, one bit of quotient at a time. */
long double fmodl(long double x, long double y) {
  union __crtl_ldbits a, b;
  unsigned long long m, d;
  int ea, eb, over;
  long double ay = fabsl(y);
  if (x != x || y != y || y == 0 || fabsl(x) - fabsl(x) != 0) return (x * y) / (x * y);
  if (fabsl(x) < ay) return x;
  if (fabsl(x) == ay) return copysignl(0.0L, x);
  a.v = frexpl(fabsl(x), &ea);
  b.v = frexpl(ay, &eb);
  m = a.p.m; d = b.p.m;
  while (1) {
    if (m >= d) m -= d;
    if (ea == eb || m == 0) break;
    over = (int)(m >> 63);
    m <<= 1; ea--;
    if (over) m -= d;                         /* 2m is in [2^64, 2d) */
  }
  if (m == 0) return copysignl(0.0L, x);
  a.p.e = 0x3FFE;
  while (!(m >> 63)) { m <<= 1; eb--; }
  a.p.m = m;
  return copysignl(ldexpl(a.v, eb), x);
}

/* r = the integer square root of the 128-bit mantissa, then one rounding: the
   root is above r + 1/2 exactly when the remainder is above r. */
long double sqrtl(long double x) {
  union __crtl_ldbits u;
  unsigned __int128 n;
  __int128 rem;
  unsigned long long r;
  int e;
  double g;
  if (x != x || x == 0) return x;
  if (x < 0) return (x - x) / (x - x);
  if (x - x != 0) return x;
  u.v = frexpl(x, &e);
  e--;                                        /* x = (m / 2^63) * 2^e */
  n = (unsigned __int128)u.p.m << 63;
  if (e & 1) { n <<= 1; e--; }
  g = sqrt((double)(unsigned long long)(n >> 64)) * 4294967296.0;
  r = g >= 18446744073709551615.0 ? ~0ULL : (unsigned long long)g;
  rem = (__int128)(n - (unsigned __int128)r * r);
  while (rem < 0) {
    unsigned long long k = (unsigned long long)((unsigned __int128)-rem / ((unsigned __int128)r * 2)) + 1;
    r -= k;
    rem = (__int128)(n - (unsigned __int128)r * r);
  }
  while (rem > (__int128)r * 2) {
    unsigned long long k = (unsigned long long)((unsigned __int128)rem / ((unsigned __int128)r * 2 + 2));
    if (k == 0) k = 1;
    r += k;
    rem = (__int128)(n - (unsigned __int128)r * r);
  }
  if (rem > (__int128)r) { r++; if (r == 0) { r = 0x8000000000000000ULL; e += 2; } }
  u.p.m = r; u.p.e = 0x3FFF;
  return ldexpl(u.v, e / 2);
}
#else
/* ldexpl: a real long double in and out (glibc's ABI under --system-libs);
   the scaling is ldexp's, at double precision. */
long double ldexpl(long double x, int e) { return ldexp(x, e); }
long double modfl(long double x, long double *ip) {
  double d, f = modf(x, &d);
  *ip = d;
  return f;
}
#endif

/* ---- float (single) variants — C99 <math.h> f-suffix family ------------- */
/* Graphics/game C (cglm etc.) calls these; pxx computes in double and narrows
   on return (correct within float precision — no separate single kernels).
   Relies on the cdecl float-return ABI fix (bug-c-float-single-return-zero). */
float fabsf(float x)  { return (float)fabs((double)x); }
float sqrtf(float x)  { return (float)sqrt((double)x); }
float sinf(float x)   { return (float)sin((double)x); }
float cosf(float x)   { return (float)cos((double)x); }
float tanf(float x)   { return (float)tan((double)x); }
float asinf(float x)  { return (float)asin((double)x); }
float acosf(float x)  { return (float)acos((double)x); }
float atanf(float x)  { return (float)atan((double)x); }
float atan2f(float y, float x) { return (float)atan2((double)y, (double)x); }
float floorf(float x) { return (float)floor((double)x); }
float ceilf(float x)  { return (float)ceil((double)x); }
float fmodf(float x, float y)  { return (float)fmod((double)x, (double)y); }
float powf(float b, float e)   { return (float)pow((double)b, (double)e); }
float expf(float x)   { return (float)exp((double)x); }
float logf(float x)   { return (float)log((double)x); }
float log2f(float x)  { return (float)log2((double)x); }
float truncf(float x) { return (float)trunc((double)x); }
float roundf(float x) { return (float)round((double)x); }
float fminf(float a, float b) { return a < b || b != b ? a : b; }
float fmaxf(float a, float b) { return a > b || b != b ? a : b; }
/* a NaN loses against a number */
double fmin(double a, double b) { return a < b || b != b ? a : b; }
double fmax(double a, double b) { return a > b || b != b ? a : b; }
float modff(float x, float *ip) {
  double di, r;
  r = modf((double)x, &di);
  *ip = (float)di;
  return (float)r;
}

/* ---- C99 additions for the QuickJS bring-up (feature-c-corpus-quickjs) --- */

/* scalbn == ldexp for binary floating point. */
double scalbn(double x, int e) { return ldexp(x, e); }

/* finite <=> the exponent is not all ones. By the bits: `x - x` of an
   infinity raised FE_INVALID, which glibc's isfinite never does (fmt
   format-test float_test.isnan checks the flags). */
int (isfinite)(double x) { unsigned long long b; __builtin_memcpy(&b, &x, 8); return ((b >> 52) & 0x7ff) != 0x7ff; }
int finite(double x) { return (isfinite)(x); }   /* the macro calls finite */
int finitef(float x) { return (isfinite)((double)x); }
void sincos(double x, double *s, double *c) { *s = sin(x); *c = cos(x); }
void sincosf(float x, float *s, float *c) { *s = (float)sin(x); *c = (float)cos(x); }

/* IEEE bit-level sign/inf/next helpers. copysign/nextafter/isinf have NO
   Pascal RTL counterpart for the case-insensitive extern bind (unlike
   sin/floor/exp), so without C bodies here any caller silently picked up a
   libc DT_NEEDED — the same trap isnan had. Bit-punning through a pointer
   cast (verified against the C frontend); handles NaN and +/-0 exactly. */
double copysign(double x, double y) {
  unsigned long long xb = *(unsigned long long *)&x;
  unsigned long long yb = *(unsigned long long *)&y;
  xb = (xb & 0x7FFFFFFFFFFFFFFFull) | (yb & 0x8000000000000000ull);
  return *(double *)&xb;
}

/* (name): math.h has a type-generic macro of it, and that header is in force
   here */
int (isinf)(double x) {
  unsigned long long b = *(unsigned long long *)&x;
  return (b & 0x7FFFFFFFFFFFFFFFull) == 0x7FF0000000000000ull;
}

/* Next representable double after x toward y (C99). Magnitude-ordered bit
   walk: same-sign doubles order like their bit patterns; stepping the bits
   by 1 is exactly one ULP, crossing zero flips through +/-0. */
double nextafter(double x, double y) {
  unsigned long long xb, ax;
  if (x != x || y != y) return x + y;   /* NaN in -> NaN out */
  if (x == y) return y;
  xb = *(unsigned long long *)&x;
  ax = xb & 0x7FFFFFFFFFFFFFFFull;
  if (ax == 0) {                        /* +/-0: smallest subnormal toward y */
    xb = (y > 0.0) ? 1ull : 0x8000000000000001ull;
  } else if ((x < y) == !(xb >> 63)) {
    xb += 1;                            /* away from zero */
  } else {
    xb -= 1;                            /* toward zero */
  }
  return *(double *)&xb;
}

/* nextafterf: the same walk over a float's 32 bits. Not nextafter on the
   widened values: the next float is not the next double (llvm
   BalancedPartitioning.cpp calls std::nextafter (float, float)). */
float nextafterf(float x, float y) {
  unsigned int xb, ax;
  if (x != x || y != y) return x + y;
  if (x == y) return y;
  xb = *(unsigned int *)&x;
  ax = xb & 0x7FFFFFFFu;
  if (ax == 0) {
    xb = (y > x) ? 1u : 0x80000001u;
  } else if ((x < y) == !(xb >> 31)) {
    xb += 1;
  } else {
    xb -= 1;
  }
  return *(float *)&xb;
}

int signbit(double x) {
  return (int)(*(unsigned long long *)&x >> 63);
}

/* nan(tag): a POSITIVE quiet NaN carrying tag's value as its payload.
 *
 * Was `(void)tag; return 0.0 / 0.0;` — wrong twice, and the header three files
 * over already documents half of it: on x86 `0.0 / 0.0` sets the SIGN BIT, so
 * printf rendered this as "-nan" where every other libc prints "nan". That is
 * exactly why the NAN macro in <math.h> spells its bits out explicitly; the
 * FUNCTION kept the mistake the macro's comment describes.
 *
 * The other half is the payload. glibc parses tag as an integer with base 0 —
 * so "12345" is decimal, "0x10" is hex, "077" is OCTAL (63), and an unparseable
 * tag is 0 — then keeps its low 51 bits, below the quiet bit. Verified against
 * gcc on all six shapes plus a payload past 2^51, which wraps. */
double nan(const char *tag) {
  unsigned long long bits = 0x7ff8000000000000ULL;
  if (tag && tag[0])
    bits |= strtoull(tag, (char **)0, 0) & 0x0007ffffffffffffULL;
  return crtl_bits2d(bits);
}

/* NaN is the only value unequal to itself (float compares are IEEE-unordered
   since b232). Body here keeps callers libc-free — the bare extern otherwise
   resolves against libc and drags in a DT_NEEDED. */
int isnan(double x) { return x != x; }

/* IEEE remainder: r = x - n*y with n = nearest integer to x/y (ties to even).
   Built on fmod; the halfway case picks the even quotient like glibc. */
double remainder(double x, double y) {
  double ay = fabs(y);
  double r = fmod(x, y);
  double ar = fabs(r);
  if (2.0 * ar > ay ||
      (2.0 * ar == ay && fmod(trunc(fabs(x) / ay), 2.0) != 0.0))
    r -= copysign(ay, r);
  return r;
}

/* expm1/log1p: correctly rounded on the dd kernels (the old small-threshold
   series lost ~10 digits right AT its 1e-5 cutoff). */
double expm1(double x) {
  crtl_dd a, r, s, v;
  int k, i;
  if (x != x) return x;
  if (x > 710.0)  return exp(x);           /* +inf */
  if (x < -80.0)  return -1.0;                    /* e^x < 2^-115 */
  if (x >= -0.35 && x <= 0.35) {
    /* sum_{k>=1} x^k/k! = x * (1 + x/2 * (1 + x/3 * (...))) in dd */
    r.hi = x; r.lo = 0.0;
    s.hi = 1.0; s.lo = 0.0;
    for (i = 22; i >= 2; i--) {
      s = crtl_dd_mul(crtl_dd_divd(r, (double)i), s);
      s = crtl_dd_addd(s, 1.0);
    }
    s = crtl_dd_mul(r, s);
    return s.hi + s.lo;
  }
  a.hi = x; a.lo = 0.0;
  s = crtl_exp_core(a, &k);
  if (k > 1000) return crtl_dd_scale(s, k);       /* -1 is below half-ulp */
  v.hi = ldexp(s.hi, k);                          /* exact: k in [-116, 1000] */
  v.lo = ldexp(s.lo, k);
  v = crtl_dd_addd(v, -1.0);
  return v.hi + v.lo;
}

double log1p(double x) {
  crtl_dd w, r, one;
  if (x != x) return x;
  if (x == -1.0) return -1.0 / ((x + 1.0) * (x + 1.0));   /* -inf */
  if (x < -1.0)  return (x - x) / (x - x);        /* NaN */
  if (isinf(x))  return x;                        /* +inf */
  if (x > -6.0e-10 && x < 6.0e-10) {
    /* log(1+x) = x*(1 - x/2 + x^2/3 - x^3/4 + ...); |x| < 2^-30 so the
       dropped x^4 term is below 2^-120 relative */
    w.hi = x; w.lo = 0.0;
    one.hi = 1.0; one.lo = 0.0;
    r = crtl_dd_divd(one, 3.0);                   /* 1/3 as a dd */
    r = crtl_dd_add(r, crtl_dd_muld(w, -0.25));   /* 1/3 - x/4 */
    r = crtl_dd_mul(r, w);
    r = crtl_dd_addd(r, -0.5);                    /* -1/2 + x/3 - x^2/4 */
    r = crtl_dd_mul(r, w);
    r = crtl_dd_addd(r, 1.0);                     /* 1 - x/2 + ... */
    r = crtl_dd_mul(r, w);
    return r.hi + r.lo;
  }
  w = crtl_2sum(1.0, x);                          /* exact dd of 1+x */
  r = crtl_log_ddx(w);
  return r.hi + r.lo;
}

/* ---- correctly-rounded hyperbolics on the dd kernels -------------------- */

/* Component negate — crtl_dd_muld(v, -1.0) routes through the Dekker split,
   whose 2^27+1 scaling OVERFLOWS above ~2^996 (asinh/acosh squared args hit
   that: x ~ 2^499 -> x^2 ~ 2^998 -> NaN). Negation is exact per component. */
static crtl_dd crtl_dd_neg(crtl_dd a) {
  crtl_dd r;
  r.hi = -a.hi; r.lo = -a.lo;
  return r;
}

/* dd sqrt: hardware/Pascal Sqrt seed (correctly rounded) + one dd Newton
   correction -> ~2^-105. a must be finite, >= 0, normal-range. */
static crtl_dd crtl_dd_sqrt(crtl_dd a) {
  double y0;
  crtl_dd y, e;
  if (a.hi == 0.0) return a;
  y0 = sqrt(a.hi);
  y.hi = y0; y.lo = 0.0;
  e = crtl_dd_add(a, crtl_dd_neg(crtl_dd_mul(y, y)));  /* a - y0^2 */
  y.lo = e.hi / (2.0 * y0);
  return crtl_fast2sum(y.hi, y.lo);
}

/* e^ax and e^-ax as dds for 0 <= ax <= 40 (both scalings exact). */
static void crtl_exp_pair(double ax, crtl_dd *ep, crtl_dd *em) {
  crtl_dd a, s;
  int k;
  a.hi = ax; a.lo = 0.0;
  s = crtl_exp_core(a, &k);
  ep->hi = ldexp(s.hi, k);  ep->lo = ldexp(s.lo, k);
  a.hi = -ax;
  s = crtl_exp_core(a, &k);
  em->hi = ldexp(s.hi, k);  em->lo = ldexp(s.lo, k);
}

/* sinh as a dd for 0 <= ax <= 40 (small args by odd Taylor — the exp
   difference cancels catastrophically below ~0.35). */
static crtl_dd crtl_sinh_dd(double ax) {
  crtl_dd r, r2, s, ep, em;
  int i;
  if (ax <= 0.35) {
    /* x * (1 + x^2/(2*3) * (1 + x^2/(4*5) * (...))) */
    r.hi = ax; r.lo = 0.0;
    r2 = crtl_dd_mul(r, r);
    s.hi = 1.0; s.lo = 0.0;
    for (i = 11; i >= 1; i--) {
      s = crtl_dd_mul(crtl_dd_divd(r2, (double)(2 * i * (2 * i + 1))), s);
      s = crtl_dd_addd(s, 1.0);
    }
    return crtl_dd_mul(r, s);
  }
  crtl_exp_pair(ax, &ep, &em);
  s = crtl_dd_add(ep, crtl_dd_muld(em, -1.0));
  return crtl_dd_muld(s, 0.5);
}

static crtl_dd crtl_cosh_dd(double ax) {
  crtl_dd s, ep, em;
  crtl_exp_pair(ax, &ep, &em);
  s = crtl_dd_add(ep, em);
  return crtl_dd_muld(s, 0.5);
}

/* NOT named sinh/cosh/tanh: those collide case-insensitively with the
   Pascal routines (the b377 broken-binding landmine) — C callers come
   through the math.h function-like macros. */
double sinh(double x) {
  double ax = fabs(x), r;
  crtl_dd s;
  int k;
  if (x != x || x == 0.0 || isinf(x)) return x;
  if (ax > 40.0) {                       /* e^-ax below dd precision */
    crtl_dd a;
    if (ax > 711.0) return x * crtl_bits2d(0x7FE0000000000000ull); /* +-inf */
    a.hi = ax; a.lo = 0.0;
    s = crtl_exp_core(a, &k);
    r = crtl_dd_scale(s, k - 1);         /* e^ax / 2 (handles overflow) */
  } else {
    s = crtl_sinh_dd(ax);
    r = s.hi + s.lo;
  }
  return x < 0.0 ? -r : r;
}

double cosh(double x) {
  double ax = fabs(x), r;
  crtl_dd s;
  int k;
  if (x != x) return x;
  if (isinf(x)) return fabs(x);
  if (ax > 40.0) {
    crtl_dd a;
    if (ax > 711.0) return crtl_bits2d(0x7FE0000000000000ull) * 2.0; /* +inf */
    a.hi = ax; a.lo = 0.0;
    s = crtl_exp_core(a, &k);
    r = crtl_dd_scale(s, k - 1);
  } else {
    s = crtl_cosh_dd(ax);
    r = s.hi + s.lo;
  }
  return r;
}

double tanh(double x) {
  double ax = fabs(x), r;
  crtl_dd s;
  if (x != x || x == 0.0) return x;
  if (ax > 20.0) return x < 0.0 ? -1.0 : 1.0;   /* 1 - 2e^-2ax, < half-ulp */
  s = crtl_dd_div(crtl_sinh_dd(ax), crtl_cosh_dd(ax));
  r = s.hi + s.lo;
  return x < 0.0 ? -r : r;
}

double acosh(double x) {
  crtl_dd p, w;
  if (x != x) return x;
  if (x < 1.0) return (x - x) / (x - x);          /* NaN */
  if (isinf(x)) return x;
  if (x > crtl_bits2d(0x58F0000000000000ull)) {   /* 2^400: x^2 near the Dekker-split limit */
    w = crtl_dd_add(crtl_log_dd(x), crtl_ln2());  /* log(2x) */
    return w.hi + w.lo;
  }
  p = crtl_2prod(x, x);                           /* exact x^2 as dd */
  p = crtl_dd_addd(p, -1.0);                      /* x^2-1, exact through 1 */
  w = crtl_dd_add(crtl_dd_sqrt(p), crtl_2sum(x, 0.0));
  w = crtl_log_ddx(w);
  return w.hi + w.lo;
}

double asinh(double x) {
  double ax = fabs(x), r;
  crtl_dd p, w;
  if (x != x || x == 0.0 || isinf(x)) return x;
  if (ax > crtl_bits2d(0x58F0000000000000ull)) {  /* 2^400 */
    w = crtl_dd_add(crtl_log_dd(ax), crtl_ln2()); /* log(2|x|) */
    r = w.hi + w.lo;
    return x < 0.0 ? -r : r;
  }
  p = crtl_2prod(ax, ax);
  p = crtl_dd_addd(p, 1.0);                       /* x^2+1 exact as dd */
  w = crtl_dd_add(crtl_dd_sqrt(p), crtl_2sum(ax, 0.0));
  w = crtl_log_ddx(w);
  r = w.hi + w.lo;
  return x < 0.0 ? -r : r;
}

/* Correctly-rounded hypot: scale by the larger magnitude's exponent, sum
   the exact squared dds, dd sqrt, scale back. NOT named hypot: Pascal
   Hypot (overloaded) collides — math.h maps it (the b377 landmine). */
double hypot(double x, double y) {
  double ax = fabs(x), ay = fabs(y), t;
  unsigned long long b;
  int e;
  crtl_dd p, s;
  if (isinf(x) || isinf(y)) return crtl_bits2d(0x7FF0000000000000ull);
  if (x != x || y != y) return x + y;              /* NaN (after inf rule) */
  if (ax < ay) { t = ax; ax = ay; ay = t; }
  if (ay == 0.0) return ax;
  if (ay < ax * crtl_bits2d(0x3C30000000000000ull))  /* ay/ax < 2^-60 */
    return ax;                                       /* offset < 2^-121 rel */
  b = *(unsigned long long *)&ax;
  if ((b >> 52) == 0ull) e = -1022; else e = (int)(b >> 52) - 1023;
  ax = ldexp(ax, -e);                              /* exact, [1,2) or subnormal-lifted */
  ay = ldexp(ay, -e);                              /* >= 2^-61: exact */
  p = crtl_dd_add(crtl_2prod(ax, ax), crtl_2prod(ay, ay));
  s = crtl_dd_sqrt(p);
  return crtl_dd_scale(s, e);
}

double atanh(double x) {
  double ax = fabs(x), r;
  crtl_dd num, den, w, w2, one;
  if (x != x || x == 0.0) return x;
  if (ax > 1.0)  return (x - x) / (x - x);        /* NaN */
  if (ax == 1.0) return x / ((1.0 - ax) * (1.0 + ax));  /* +-inf */
  if (ax < 9.3e-10) {
    /* |x| < 2^-30: the (1+x)/(1-x) route computes through q ~ 1, whose
       ~2^-106 ABSOLUTE dd error becomes half-ulp RELATIVE error at the
       x-sized result. Direct odd series is relative-exact:
       x*(1 + x^2/3 + x^4/5), dropped term < 2^-180 relative. */
    w.hi = ax; w.lo = 0.0;
    w2 = crtl_dd_mul(w, w);
    one.hi = 1.0; one.lo = 0.0;
    num = crtl_dd_divd(one, 5.0);
    num = crtl_dd_mul(num, w2);
    num = crtl_dd_add(num, crtl_dd_divd(one, 3.0));
    num = crtl_dd_mul(num, w2);
    num = crtl_dd_addd(num, 1.0);
    num = crtl_dd_mul(num, w);
    r = num.hi + num.lo;
    return x < 0.0 ? -r : r;
  }
  num = crtl_2sum(1.0, ax);                       /* exact */
  den = crtl_2sum(1.0, -ax);                      /* exact */
  w = crtl_log_ddx(crtl_dd_div(num, den));
  w = crtl_dd_muld(w, 0.5);
  r = w.hi + w.lo;
  return x < 0.0 ? -r : r;
}

/* ---- the rest of C99's <math.h> ------------------------------------------
   feature-crtl-the-rest-of-c99-math */

/* 1 when the double is an odd multiple of its last place */
static int crtl_odd_ulp(double x) { return (int)(*(unsigned long long *)&x & 1ull); }

/* a + b rounded to odd: a second rounding to fewer bits is then the only one */
static double crtl_add_odd(double a, double b) {
  crtl_dd s = crtl_2sum(a, b);
  unsigned long long u;
  if (s.lo != 0.0 && !crtl_odd_ulp(s.hi)) {
    u = *(unsigned long long *)&s.hi;
    if ((s.lo > 0.0) == (s.hi > 0.0)) u += 1; else u -= 1;
    return crtl_bits2d(u);
  }
  return s.hi;
}

/* x*y + z with one rounding (Boldo and Melquiond: the exact product and sum,
   the tails added to odd). A result in the subnormal range rounds twice. */
double fma(double x, double y, double z) {
  int ex, ey, ez, e;
  crtl_dd p, s;
  double r;
  if (!(isfinite)(x) || !(isfinite)(y) || !(isfinite)(z) || x == 0.0 || y == 0.0)
    return x * y + z;
  if (z == 0.0) return x * y;
  x = frexp(x, &ex); y = frexp(y, &ey); e = ex + ey;
  r = frexp(z, &ez);
  if (ez - e > 200) return z;                      /* the product is below z's last place */
  if (ez - e < -200) r = r < 0.0 ? -ldexp(1.0, -200) : ldexp(1.0, -200);
  else r = ldexp(r, ez - e);
  p = crtl_2prod(x, y);
  s = crtl_2sum(p.hi, r);
  if (s.hi == 0.0) return ldexp(p.lo + s.lo, e);
  return ldexp(s.hi + crtl_add_odd(p.lo, s.lo), e);
}

float fmaf(float x, float y, float z) {
  double p = (double)x * (double)y;                /* exact */
  if (!(isfinite)(p) || !(isfinite)((double)z)) return (float)(p + (double)z);
  return (float)crtl_add_odd(p, (double)z);
}

double fdim(double x, double y) {
  if (x != x || y != y) return x + y;
  return x > y ? x - y : 0.0;
}

int ilogb(double x) {
  int e;
  if (x == 0.0 || x != x) return -2147483647 - 1;  /* FP_ILOGB0, FP_ILOGBNAN */
  if (!(isfinite)(x)) return 2147483647;
  frexp(x, &e);
  return e - 1;
}

double logb(double x) {
  if (x == 0.0) return -1.0 / fabs(x);
  if (!(isfinite)(x)) return x * x;
  return (double)ilogb(x);
}

double scalbln(double x, long n) {
  if (n > 5000) n = 5000;
  if (n < -5000) n = -5000;
  return ldexp(x, (int)n);
}

double nexttoward(double x, long double y) {
  if (y != y) return (double)y;
  if ((long double)x == y) return (double)y;
  return nextafter(x, (long double)x < y ? 1e308 * 10.0 : -1e308 * 10.0);
}

/* the remainder, and the low three bits of the quotient with its sign */
double remquo(double x, double y, int *quo) {
  double ax, ay = fabs(y);
  int q = 0, neg = crtl_signbit_d(x) != crtl_signbit_d(y), nx = crtl_signbit_d(x);
  *quo = 0;
  if (x != x || y != y || y == 0.0 || !(isfinite)(x)) return (x * y) / (x * y);
  if (!(isfinite)(y)) return x;
  ax = fabs(x);
  if (ay <= 1e307) ax = fmod(ax, 8.0 * ay);
  if (ay <= 4e307 && ax >= 4.0 * ay) { ax -= 4.0 * ay; q += 4; }
  if (ay <= 8e307 && ax >= 2.0 * ay) { ax -= 2.0 * ay; q += 2; }
  if (ax >= ay) { ax -= ay; q += 1; }
  if (ax > ay - ax || (ax == ay - ax && (q & 1))) { ax -= ay; q += 1; }
  q &= 7;
  *quo = neg ? -q : q;
  return nx ? -ax : ax;
}

/* erf for 0 <= x < 6: 2/sqrt(pi) * exp(-x^2) * sum 2^n x^(2n+1) / (2n+1)!!,
   every term positive */
static crtl_dd crtl_erf_dd(double x) {
  crtl_dd x2 = crtl_2prod(x, x), t, s, e, c;
  int n, k;
  t.hi = x; t.lo = 0.0;
  s = t;
  for (n = 1; n < 400; n++) {
    t = crtl_dd_divd(crtl_dd_mul(crtl_dd_muld(t, 2.0), x2), (double)(2 * n + 1));
    s = crtl_dd_add(s, t);
    if (t.hi < s.hi * 1e-33) break;
  }
  e = crtl_exp_core(crtl_dd_muld(x2, -1.0), &k);
  s = crtl_dd_mul(s, e);
  s.hi = ldexp(s.hi, k); s.lo = ldexp(s.lo, k);
  c = crtl_dd_sqrt(crtl_pi());
  return crtl_dd_div(crtl_dd_muld(s, 2.0), c);
}

double erf(double x) {
  double ax = fabs(x), r;
  crtl_dd s;
  if (x != x || x == 0.0) return x;
  if (ax >= 6.0) r = 1.0;
  else if (ax < 1e-150) return x * 1.1283791670955126;
  else { s = crtl_erf_dd(ax); r = s.hi + s.lo; }
  return x < 0.0 ? -r : r;
}

double erfc(double x) {
  crtl_dd s, one;
  double f;
  int n, k;
  if (x != x) return x;
  if (x <= -6.0) return 2.0;
  if (x > 27.3) return 0.0;
  if (x < 5.0) {
    if (fabs(x) < 1e-20) return 1.0;
    s = crtl_erf_dd(fabs(x));
    if (x > 0.0) s = crtl_dd_muld(s, -1.0);
    s = crtl_dd_addd(s, 1.0);
    return s.hi + s.lo;
  }
  /* exp(-x^2)/sqrt(pi) / (x + (1/2)/(x + 1/(x + (3/2)/(x + ...)))) */
  f = x;
  for (n = 60; n >= 1; n--) f = x + 0.5 * n / f;
  s = crtl_exp_core(crtl_dd_muld(crtl_2prod(x, x), -1.0), &k);
  one.hi = f; one.lo = 0.0;
  s = crtl_dd_div(s, crtl_dd_mul(one, crtl_dd_sqrt(crtl_pi())));
  return crtl_dd_scale(s, k);
}

/* log(gamma(x)) for x > 0: moved up to 20 and beyond, then Stirling's series */
static crtl_dd crtl_lgamma_dd(double x) {
  static const double num[] = { 1, -1, 1, -1, 1, -691, 1, -3617, 43867, -174611 };
  static const double den[] = { 12, 360, 1260, 1680, 1188, 360360, 156, 122400, 244188, 125400 };
  crtl_dd z, p, l, s, t, iz, iz2;
  int i, moved = 0;
  z.hi = x; z.lo = 0.0;
  p.hi = 1.0; p.lo = 0.0;
  while (z.hi < 20.0) { p = crtl_dd_mul(p, z); z = crtl_dd_addd(z, 1.0); moved = 1; }
  t.hi = 1.0; t.lo = 0.0;
  iz = crtl_dd_div(t, z);
  iz2 = crtl_dd_mul(iz, iz);
  s.hi = 0.0; s.lo = 0.0;
  for (i = 9; i >= 0; i--) {
    s = crtl_dd_mul(s, iz2);
    t.hi = num[i]; t.lo = 0.0;
    s = crtl_dd_add(s, crtl_dd_divd(t, den[i]));
  }
  s = crtl_dd_mul(s, iz);
  l = crtl_log_ddx(z);
  /* (z - 1/2) (log z - 1) - 1/2 + log(2 pi)/2 */
  t = crtl_dd_mul(crtl_dd_addd(z, -0.5), crtl_dd_addd(l, -1.0));
  t = crtl_dd_addd(t, -0.5);
  t = crtl_dd_add(t, crtl_dd_muld(crtl_log_ddx(crtl_dd_muld(crtl_pi(), 2.0)), 0.5));
  t = crtl_dd_add(t, s);
  if (moved) t = crtl_dd_add(t, crtl_dd_muld(crtl_log_ddx(p), -1.0));
  return t;
}

/* sin(pi x) */
static double crtl_sinpi(double x) {
  double r = fmod(x, 2.0);
  if (r > 1.0) r -= 2.0;
  if (r < -1.0) r += 2.0;
  if (r > 0.5) r = 1.0 - r;
  if (r < -0.5) r = -1.0 - r;
  return sin(r * 3.141592653589793);
}

int signgam;

double lgamma_r(double x, int *sg) {
  crtl_dd r;
  double s;
  *sg = 1;
  if (x != x) return x;
  if (!(isfinite)(x)) return fabs(x);
  if (x == 0.0) { if (crtl_signbit_d(x)) *sg = -1; return 1.0 / fabs(x); }
  if (x < 0.0) {
    if (x == floor(x)) return 1.0 / fabs(x - x);
    if (x > -1e-20) { *sg = -1; return -log(-x); }
    s = crtl_sinpi(x);                             /* gamma(x) = -pi / (sin(pi x) x gamma(-x)) */
    if (s > 0.0) *sg = -1;
    s = s * x;
    r = crtl_lgamma_dd(-x);
    return log(3.141592653589793 / fabs(s)) - (r.hi + r.lo);
  }
  if (x == 1.0 || x == 2.0) return 0.0;
  if (x < 1e-20) return -log(x);
  if (x > 2.6e305) return 1e308 * 10.0;
  r = crtl_lgamma_dd(x);
  return r.hi + r.lo;
}

double lgamma(double x) { return lgamma_r(x, &signgam); }

double tgamma(double x) {
  double r, s;
  int i;
  if (x != x) return x;
  if (x == 0.0) return 1.0 / x;
  if (!(isfinite)(x)) return x > 0.0 ? x : x - x;
  if (x < 0.0) {
    if (x == floor(x)) return (x - x) / (x - x);
    if (x > -1e-20) return 1.0 / x;
    if (x < -185.0) return crtl_sinpi(x) > 0.0 ? -0.0 : 0.0;
    s = crtl_sinpi(x);
    if (x < -170.0)                                /* gamma(-x) is out of range */
      return -3.141592653589793 / (s * x) * crtl_exp_dd(crtl_dd_muld(crtl_lgamma_dd(-x), -1.0));
    return -3.141592653589793 / (s * x * tgamma(-x));
  }
  if (x > 171.7) return 1e308 * 10.0;
  if (x < 1e-20) return 1.0 / x;
  if (x == floor(x) && x <= 23.0) {
    r = 1.0;
    for (i = 2; i < (int)x; i++) r *= i;
    return r;
  }
  return crtl_exp_dd(crtl_lgamma_dd(x));
}

float lgammaf_r(float x, int *sg) { return (float)lgamma_r((double)x, sg); }

float cbrtf(float x)   { return (float)cbrt((double)x); }
float sinhf(float x)   { return (float)sinh((double)x); }
float coshf(float x)   { return (float)cosh((double)x); }
float tanhf(float x)   { return (float)tanh((double)x); }
float asinhf(float x)  { return (float)asinh((double)x); }
float acoshf(float x)  { return (float)acosh((double)x); }
float atanhf(float x)  { return (float)atanh((double)x); }
float exp2f(float x)   { return (float)exp2((double)x); }
float expm1f(float x)  { return (float)expm1((double)x); }
float log10f(float x)  { return (float)log10((double)x); }
float log1pf(float x)  { return (float)log1p((double)x); }
float erff(float x)    { return (float)erf((double)x); }
float erfcf(float x)   { return (float)erfc((double)x); }
float lgammaf(float x) { return (float)lgamma((double)x); }
float tgammaf(float x) { return (float)tgamma((double)x); }
float rintf(float x)   { return (float)rint((double)x); }
float nearbyintf(float x) { return (float)rint((double)x); }
float logbf(float x)   { return (float)logb((double)x); }
int   ilogbf(float x)  { return ilogb((double)x); }
long  lrintf(float x)  { return (long)rint((double)x); }
long  lroundf(float x) { return (long)round((double)x); }
long long llrintf(float x)  { return (long long)rint((double)x); }
long long llroundf(float x) { return (long long)round((double)x); }
float hypotf(float x, float y) { return (float)hypot((double)x, (double)y); }
float fdimf(float x, float y)  { return (float)fdim((double)x, (double)y); }
float copysignf(float x, float y) { return (float)copysign((double)x, (double)y); }
float remainderf(float x, float y) { return (float)remainder((double)x, (double)y); }
float remquof(float x, float y, int *q) { return (float)remquo((double)x, (double)y, q); }
float frexpf(float x, int *e) { return (float)frexp((double)x, e); }
float ldexpf(float x, int e)  { return (float)ldexp((double)x, e); }
float scalbnf(float x, int e) { return (float)ldexp((double)x, e); }
float scalblnf(float x, long e) { return (float)scalbln((double)x, e); }
float nanf(const char *tag)   { return (float)nan(tag); }
float nexttowardf(float x, long double y) {
  if (y != y) return (float)y;
  if ((long double)x == y) return (float)y;
  return nextafterf(x, (long double)x < y ? (float)(1e308 * 10.0) : (float)(-1e308 * 10.0));
}

double significand(double x)
{
  int e;
  if (x == 0 || x != x || x - x != 0) return x;
  return frexp(x, &e) * 2;
}

double drem(double x, double y) { return remainder(x, y); }

/* log of the gamma function, as in glibc and SVID */
double gamma(double x) { return lgamma(x); }

double nextup(double x) { return nextafter(x, 1e308 * 10.0); }
double nextdown(double x) { return nextafter(x, -1e308 * 10.0); }

double scalb(double x, double e)
{
  if (x != x || e != e) return x * e;
  if (e - e != 0) return e > 0 ? x * e : (x == 0 ? x : x / -e);
  if (rint(e) != e) return (x - x) / (x - x);
  if (e > 65000) return scalbn(x, 65000);
  if (e < -65000) return scalbn(x, -65000);
  return scalbn(x, (int)e);
}

/* ---- the long double functions (C99 7.12) -------------------------------- */
#if defined(__x86_64__)
/* x87: the operands by address, as an asm operand of pxx is a register. */
static long double __crtl_x87_yl2x(long double y, long double x) {      /* y * log2(x) */
  long double r;
  __asm__ volatile("fldt (%1)\n\tfldt (%2)\n\tfyl2x\n\tfstpt (%0)" : : "r"(&r), "r"(&y), "r"(&x) : "memory");
  return r;
}
static long double __crtl_x87_yl2xp1(long double y, long double x) {    /* y * log2(1 + x), |x| < 0.29 */
  long double r;
  __asm__ volatile("fldt (%1)\n\tfldt (%2)\n\tfyl2xp1\n\tfstpt (%0)" : : "r"(&r), "r"(&y), "r"(&x) : "memory");
  return r;
}
static long double __crtl_x87_2xm1(long double x) {                     /* 2^x - 1, |x| <= 1 */
  long double r;
  __asm__ volatile("fldt (%1)\n\tf2xm1\n\tfstpt (%0)" : : "r"(&r), "r"(&x) : "memory");
  return r;
}
static long double __crtl_x87_atan2(long double y, long double x) {
  long double r;
  __asm__ volatile("fldt (%1)\n\tfldt (%2)\n\tfpatan\n\tfstpt (%0)" : : "r"(&r), "r"(&y), "r"(&x) : "memory");
  return r;
}
static long double __crtl_x87_sin(long double x) {                      /* |x| <= pi/4 */
  long double r;
  __asm__ volatile("fldt (%1)\n\tfsin\n\tfstpt (%0)" : : "r"(&r), "r"(&x) : "memory");
  return r;
}
static long double __crtl_x87_cos(long double x) {
  long double r;
  __asm__ volatile("fldt (%1)\n\tfcos\n\tfstpt (%0)" : : "r"(&r), "r"(&x) : "memory");
  return r;
}

#define __CRTL_INFL  (0x1p16383L * 0x1p16383L)
#define __CRTL_L2E   1.442695040888963407359924681001892137L
#define __CRTL_LN2   0.693147180559945309417232121458176568L
#define __CRTL_LN2HI 0xb.17217f7p-4L            /* ln 2 in two parts: k * HI is exact */
#define __CRTL_LN2LO 0xd.1cf79abc9e3b398p-36L

static int __crtl_finitel(long double x) { return x - x == 0; }

long double rintl(long double x) { return __crtl_rintl(x); }
long double nearbyintl(long double x) { return __crtl_rintl(x); }

long double fmaxl(long double x, long double y) {
  if (x != x) return y;
  if (y != y) return x;
  return x < y ? y : x;
}
long double fminl(long double x, long double y) {
  if (x != x) return y;
  if (y != y) return x;
  return y < x ? y : x;
}
long double fdiml(long double x, long double y) {
  if (x != x || y != y) return x + y;
  return x > y ? x - y : 0.0L;
}
long double nanl(const char *tag) { return nan(tag); }

int ilogbl(long double x) {
  int e;
  if (x == 0 || x != x) return -2147483647 - 1;       /* glibc's x86 answer for a NaN too */
  if (!__crtl_finitel(x)) return 2147483647;
  frexpl(x, &e);
  return e - 1;
}
long double logbl(long double x) {
  if (x != x) return x;
  if (!__crtl_finitel(x)) return x * x;
  if (x == 0) return -1.0L / fabsl(x);
  return ilogbl(x);
}
long double scalbnl(long double x, int e) { return ldexpl(x, e); }
long double scalblnl(long double x, long e) {
  return ldexpl(x, e > 100000 ? 100000 : e < -100000 ? -100000 : (int)e);
}

long double nextafterl(long double x, long double y) {
  union __crtl_ldbits u;
  if (x != x || y != y) return x + y;
  if (x == y) return y;
  u.v = x;
  if (x == 0) { u.p.m = 1; u.p.e = y > 0 ? 0 : 0x8000; return u.v; }
  if ((x < y) == (x > 0)) {                     /* away from zero */
    u.p.m++;
    if (u.p.m == 0 || (u.p.m == 0x8000000000000000ULL && (u.p.e & 0x7FFF) == 0)) {
      u.p.m = 0x8000000000000000ULL; u.p.e++;
    }
  } else {
    if (u.p.m == 0x8000000000000000ULL && (u.p.e & 0x7FFF) != 0) {
      u.p.e--;
      u.p.m = (u.p.e & 0x7FFF) ? ~0ULL : 0x7FFFFFFFFFFFFFFFULL;
    } else u.p.m--;
  }
  return u.v;
}
long double nexttowardl(long double x, long double y) { return nextafterl(x, y); }

/* fprem1: exact; the last step leaves three bits of the quotient in the flags */
long double remquol(long double x, long double y, int *quo) {
  long double r;
  unsigned short sw = 0;
  int q;
  *quo = 0;
  if (x != x || y != y || y == 0 || !__crtl_finitel(x)) return (x * y) / (x * y);
  if (!__crtl_finitel(y)) return x;
  r = x;
  do {
    __asm__ volatile("fldt (%1)\n\tfldt (%0)\n\tfprem1\n\tfnstsw %%ax\n\tmovw %%ax, (%2)\n\tfstpt (%0)\n\tfstp %%st(0)"
                     : : "r"(&r), "r"(&y), "r"(&sw) : "memory", "rax");
  } while (sw & 0x400);
  q = (sw >> 9 & 1) | (sw >> 13 & 2) | (sw >> 6 & 4);
  *quo = (x < 0) != (y < 0) ? -q : q;
  return r == 0 ? copysignl(0.0L, x) : r;
}
long double remainderl(long double x, long double y) { int q; return remquol(x, y, &q); }

/* a + b = s + *e exactly */
static long double __crtl_twosuml(long double a, long double b, long double *e) {
  long double s = a + b, t = s - a;
  *e = (a - (s - t)) + (b - t);
  return s;
}
/* x * y + z with one rounding (Boldo and Melquiond): the exact product as two
   parts, then the small parts are added to odd. */
long double fmal(long double x, long double y, long double z) {
  union __crtl_ldbits a, b, o;
  unsigned __int128 p;
  long double h, l, t, s, e;
  int ex, ey, ez, neg;
  if (!__crtl_finitel(x) || !__crtl_finitel(y) || x == 0 || y == 0) return x * y + z;
  if (!__crtl_finitel(z)) return z;
  a.v = frexpl(x, &ex); b.v = frexpl(y, &ey);
  neg = (x < 0) != (y < 0);
  p = (unsigned __int128)a.p.m * b.p.m;         /* |x y| = p * 2^(ex + ey - 128) */
  h = (long double)(unsigned long long)(p >> 64);
  l = (long double)(unsigned long long)p * 0x1p-64L;
  if (neg) { h = -h; l = -l; }
  ex += ey - 64;
  if (z == 0) return ldexpl(h + l, ex);
  t = frexpl(z, &ez);
  if (ez - ex > 300) { ex = ez - 300; h = copysignl(1.0L, h); l = 0; }
  else if (ez - ex < -200) ez = ex - 200;
  z = ldexpl(t, ez - ex);
  h = __crtl_twosuml(h, l, &l);
  l = __crtl_twosuml(z, l, &t);
  h = __crtl_twosuml(h, l, &s);
  o.v = __crtl_twosuml(t, s, &e);
  if (e != 0 && !(o.p.m & 1)) {
    if ((e > 0) == (o.v > 0)) o.p.m++;
    else if (o.p.m == 0x8000000000000000ULL) { o.p.m = ~0ULL; o.p.e--; }
    else o.p.m--;
  }
  return ldexpl(h + o.v, ex);
}

long double hypotl(long double x, long double y) {
  int e, f;
  long double t;
  x = fabsl(x); y = fabsl(y);
  if ((x == x && !__crtl_finitel(x)) || (y == y && !__crtl_finitel(y))) return __CRTL_INFL;
  if (x != x || y != y) return x + y;
  if (x < y) { t = x; x = y; y = t; }
  if (y == 0) return x;
  x = frexpl(x, &e); y = frexpl(y, &f);
  if (e - f > 66) return ldexpl(x, e);
  y = ldexpl(y, f - e);
  return ldexpl(sqrtl(x * x + y * y), e);
}

long double cbrtl(long double x) {
  int e, k;
  long double m, t;
  if (x == 0 || !__crtl_finitel(x)) return x;
  m = frexpl(x, &e);
  k = e % 3; if (k < 0) k += 3;
  m = ldexpl(m, k);
  t = cbrt((double)m);
  t -= (t * t * t - m) / (3 * t * t);
  return ldexpl(t, (e - k) / 3);
}

/* logarithms: the x87's are good to the last bit but one */
static long double __crtl_logl(long double x, long double scale) {
  if (x != x) return x;
  if (x == 0) return -1.0L / fabsl(x);
  if (x < 0) return (x - x) / (x - x);
  if (!__crtl_finitel(x)) return x;
  return __crtl_x87_yl2x(scale, x);
}
long double logl(long double x) { return __crtl_logl(x, __CRTL_LN2); }
long double log2l(long double x) { return __crtl_logl(x, 1.0L); }
long double log10l(long double x) { return __crtl_logl(x, 0.301029995663981195213738894724493026L); }
long double log1pl(long double x) {
  if (fabsl(x) < 0x1p-66L) return x;
  if (fabsl(x) < 0.25L) return __crtl_x87_yl2xp1(__CRTL_LN2, x);
  return __crtl_logl(1 + x, __CRTL_LN2);
}

/* x = k ln 2 + r: f = e^r - 1 */
static long double __crtl_expr(long double x, int *k) {
  long double n = __crtl_rintl(x * __CRTL_L2E);
  *k = (int)n;
  return __crtl_x87_2xm1(((x - n * __CRTL_LN2HI) - n * __CRTL_LN2LO) * __CRTL_L2E);
}
long double expl(long double x) {
  int k;
  long double f;
  if (x != x) return x;
  if (x > 11357.0L) return __crtl_finitel(x) ? __CRTL_INFL : x;
  if (x < -11400.0L) return 0.0L;
  f = __crtl_expr(x, &k);
  return ldexpl(1 + f, k);
}
long double expm1l(long double x) {
  int k;
  long double f;
  if (x != x || fabsl(x) < 0x1p-66L) return x;
  if (x > 11357.0L) return __crtl_finitel(x) ? __CRTL_INFL : x;
  if (x < -50.0L) return -1.0L;
  f = __crtl_expr(x, &k);
  if (k == 0) return f;
  if (k > 100) return ldexpl(1 + f, k);
  return ldexpl(f, k) + (ldexpl(1.0L, k) - 1);
}
long double exp2l(long double x) {
  long double n;
  if (x != x) return x;
  if (x >= 16384.0L) return __crtl_finitel(x) ? __CRTL_INFL : x;
  if (x < -16500.0L) return 0.0L;
  n = __crtl_rintl(x);
  return ldexpl(1 + __crtl_x87_2xm1(x - n), (int)n);
}

/* the high 128 bits of a product of two 128-bit mantissas */
static unsigned __int128 __crtl_mulh128(unsigned __int128 a, unsigned __int128 b) {
  unsigned long long ah = (unsigned long long)(a >> 64), al = (unsigned long long)a;
  unsigned long long bh = (unsigned long long)(b >> 64), bl = (unsigned long long)b;
  unsigned __int128 m1 = (unsigned __int128)ah * bl, m2 = (unsigned __int128)al * bh;
  unsigned __int128 lo = ((unsigned __int128)al * bl >> 64) + (unsigned long long)m1 + (unsigned long long)m2;
  return (unsigned __int128)ah * bh + (m1 >> 64) + (m2 >> 64) + (lo >> 64);
}
/* x^y as (x^n)(x^f): the whole part by squaring at 128 bits, the fraction by
   logarithm. x^n is kept as mantissa and exponent, so it cannot overflow. */
long double powl(long double x, long double y) {
  union __crtl_ldbits u;
  unsigned __int128 b, r;
  unsigned long long n;
  long double ay, est, f, g, h, v;
  long eb, er;
  int e, neg = 0, yint, yodd;
  if (y == 0 || x == 1) return 1.0L;
  if (x != x || y != y) return x + y;
  ay = fabsl(y);
  yint = truncl(y) == y;
  yodd = yint && ay < 0x1p64L && fmodl(ay, 2.0L) == 1;
  if (x == 0) {
    if (y > 0) return yodd ? x : 0.0L;
    return yodd ? 1.0L / x : 1.0L / fabsl(x);
  }
  if (!__crtl_finitel(y)) {
    if (fabsl(x) == 1) return 1.0L;
    return (fabsl(x) > 1) == (y > 0) ? ay : 0.0L;
  }
  if (!__crtl_finitel(x)) {
    if (y > 0) return x < 0 && !yodd ? -x : x;
    return x < 0 && yodd ? -0.0L : 0.0L;
  }
  if (x < 0) {
    if (!yint) return (x - x) / (x - x);
    neg = yodd; x = -x;
    if (x == 1) return neg ? -1.0L : 1.0L;
  }
  est = __crtl_x87_yl2x(y, x);
  if (est > 16400 || est < -16500) { v = est > 0 ? __CRTL_INFL : 0.0L; return neg ? -v : v; }
  if (ay >= 0x1p63L) {                          /* x is within 2^-49 of 1 */
    f = __crtl_rintl(est);
    v = ldexpl(1 + __crtl_x87_2xm1(est - f), (int)f);
    return neg ? -v : v;
  }
  u.v = frexpl(x, &e);                          /* x = u.v 2^e, u.v in [1/2, 1) */
  n = (unsigned long long)ay;
  f = ay - (long double)n;
  b = (unsigned __int128)u.p.m << 64; eb = e;
  r = 0; er = 1;                                /* r = 0 stands for one: 1/2 * 2^1 */
  while (n) {
    if (n & 1) {
      if (r == 0) { r = b; er = eb; }
      else {
        r = __crtl_mulh128(r, b); er += eb;
        if (!(r >> 127)) { r <<= 1; er--; }
      }
    }
    n >>= 1;
    if (n) { b = __crtl_mulh128(b, b); eb *= 2; if (!(b >> 127)) { b <<= 1; eb--; } }
  }
  if (r == 0) { h = 0.5L; v = 0; }
  else {
    h = (long double)(unsigned long long)(r >> 64) * 0x1p-64L;
    v = (long double)(unsigned long long)r * 0x1p-128L;
  }
  if (y < 0) {                                  /* 1/(h + v) */
    long double q = 1 / h;
    v = fmal(-q, h, 1.0L) - v * q;
    v = v * q; h = q; er = -er;
  }
  if (f != 0) {                                 /* x^f = 2^(e f) m^f, m = u.v near one */
    long double fh, fl, a, c;
    if (u.v < 0.707106781186547524400844362104849039L) { u.v *= 2; e--; }
    if (y < 0) f = -f;
    fh = (f * 0x1p32L); fh = __crtl_rintl(fh) * 0x1p-32L; fl = f - fh;
    a = fh * e;                                 /* exact: 32 + 15 bits */
    c = __crtl_rintl(a);
    g = (a - c) + fl * e + __crtl_x87_yl2x(f, u.v);
    er += (long)c;
    a = __crtl_rintl(g); g -= a; er += (long)a;
    g = __crtl_x87_2xm1(g);
    v += h * g; 
  }
  v = ldexpl(h + v, (int)er);
  return neg ? -v : v;
}

/* 2/pi: the first word is the 64 zeros before the point */
static const unsigned long long __crtl_2opi[] = { 0,
  0xa2f9836e4e441529ULL, 0xfc2757d1f534ddc0ULL, 0xdb6295993c439041ULL, 0xfe5163abdebbc561ULL, 0xb7246e3a424dd2e0ULL,
  0x06492eea09d1921cULL, 0xfe1deb1cb129a73eULL, 0xe88235f52ebb4484ULL, 0xe99c7026b45f7e41ULL, 0x3991d639835339f4ULL,
  0x9c845f8bbdf9283bULL, 0x1ff897ffde05980fULL, 0xef2f118b5a0a6d1fULL, 0x6d367ecf27cb09b7ULL, 0x4f463f669e5fea2dULL,
  0x7527bac7ebe5f17bULL, 0x3d0739f78a5292eaULL, 0x6bfb5fb11f8d5d08ULL, 0x56033046fc7b6babULL, 0xf0cfbc209af4361dULL,
  0xa9e391615ee61b08ULL, 0x6599855f14a06840ULL, 0x8dffd8804d732731ULL, 0x06061556ca73a8c9ULL, 0x60e27bc08c6b47c4ULL,
  0x19c367cddce8092aULL, 0x8359c4768b961ca6ULL, 0xddaf44d15719053eULL, 0xa5ff07053f7e33e8ULL, 0x32c2de4f98327dbbULL,
  0xc33d26ef6b1e5ef8ULL, 0x9f3a1f35caf27f1dULL, 0x87f121907c7c246aULL, 0xfa6ed5772d30433bULL, 0x15c614b59d19c3c2ULL,
  0xc4ad414d2c5d000cULL, 0x467d862d71e39ac6ULL, 0x9b0062337cd2b497ULL, 0xa7b4d55537f63ed7ULL, 0x1810a3fc764d2a9dULL,
  0x64abd770f87c6357ULL, 0xb07ae715175649c0ULL, 0xd9d63b3884a7cb23ULL, 0x24778ad623545ab9ULL, 0x1f001b0af1dfce19ULL,
  0xff319f6a1e666157ULL, 0x9947fbacd87f7eb7ULL, 0x652289e83260bfe6ULL, 0xcdc4ef09366cd43fULL, 0x5dd7de16de3b5892ULL,
  0x9bde2822d2e88628ULL, 0x4d58e232cac616e3ULL, 0x08cb7de050c017a7ULL, 0x1df35be01834132eULL, 0x6212830148835b8eULL,
  0xf57fb0adf2e91e43ULL, 0x4a48d36710d8ddaaULL, 0x425faece616aa428ULL, 0x0ab499d3f2a6067fULL, 0x775c83c2a3883c61ULL,
  0x78738a5a8cafbdd7ULL, 0x6f63a62dcbbff4efULL, 0x818d67c12645ca55ULL, 0x36d9cad2a8288d61ULL, 0xc277c9121426049bULL,
  0x4612c459c444c5c8ULL, 0x91b24df31700ad43ULL, 0xd4e5492910d5fdfcULL, 0xbe00cc941eeece70ULL, 0xf53e1380f1ecc3e7ULL,
  0xb328f8c79405933eULL, 0x71c1b3092ef3450bULL, 0x9c12887b20ab9fb5ULL, 0x2ec292472f327b6dULL, 0x550c90a7721fe76bULL,
  0x96cb314a1679e279ULL, 0x4189dff49794e884ULL, 0xe6e29731996bed88ULL, 0x365f5f0efdbbb49aULL, 0x486ca46742727132ULL,
  0x5d8db8159f09e5bcULL, 0x25318d3974f71c05ULL, 0x30010c0d68084b58ULL, 0xee2c90aa4702e774ULL, 0x24d6bda67df77248ULL,
  0x6eef169fa6948ef6ULL, 0x91b45153d1f20acfULL, 0x3398207e4bf56863ULL, 0xb25f3edd035d407fULL, 0x8985295255c06437ULL,
  0x10d86d324832754cULL, 0x5bd4714e6e5445c1ULL, 0x090b69f52ad56614ULL, 0x9d072750045ddb3bULL, 0xb4c576ea17f9877dULL,
  0x6b49ba271d296996ULL, 0xacccc65414ad6ae2ULL, 0x9089d98850722cbeULL, 0xa4049407777030f3ULL, 0x27fc00a871ea49c2ULL,
  0x663de06483dd9797ULL, 0x3fa3fd94438c860dULL, 0xde41319d39928c70ULL, 0xdde7b7173bdf082bULL, 0x3715a0805c93805aULL,
  0x921110d8e80faf80ULL, 0x6c4bffdb0f903876ULL, 0x185915a562bbcb61ULL, 0xb989c7bd401004f2ULL, 0xd2277549f6b6ebbbULL,
  0x22dbaa140a2f2689ULL, 0x768364333b091a94ULL, 0x0eaa3a51c2a31daeULL, 0xedaf12265c4dc26dULL, 0x9c7a2d9756c0833fULL,
  0x03f6f0098c402b99ULL, 0x316d07b43915200cULL, 0x5bc3d8c492f54badULL, 0xc6a5ca4ecd37a736ULL, 0xa9e69492ab6842ddULL,
  0xde6319ef8c76528bULL, 0x6837dbfcaba1ae31ULL, 0x15dfa1ae00dafb0cULL, 0x664d64b705ed3065ULL, 0x29bf56573aff47b9ULL,
  0xf96af3be75df9328ULL, 0x3080abf68c6615cbULL, 0x040622fa1de4d9a4ULL, 0xb33d8f1b5709cd36ULL, 0xe9424ea4be13b523ULL,
  0x331aaaf0a8654fa5ULL, 0xc1d20f3f0bcd785bULL, 0x76f923048b7b7217ULL, 0x8953a6c6e26e6f00ULL, 0xebef584a9bb7dac4ULL,
  0xba66aacfcf761d02ULL, 0xd12df1b1c1998c77ULL, 0xadc3da4886a05df7ULL, 0xf480c62ff0ac9aecULL, 0xddbc5c3f6dded01fULL,
  0xc790b6db2a3a25a3ULL, 0x9aaf009353ad0457ULL, 0xb6b42d297e804ba7ULL, 0x07da0eaa76a1597bULL, 0x2a12162db7dcfde5ULL,
  0xfafedb89fdbe896cULL, 0x76e4fca90670803eULL, 0x156e85ff87fd073eULL, 0x2833676186182aeaULL, 0xbd4dafe7b36e6d8fULL,
  0x3967955bbf3148d7ULL, 0x8416df30432dc735ULL, 0x6125ce70c9b8cb30ULL, 0xfd6cbfa200a4e46cULL, 0x05a0dd5a476f21d2ULL,
  0x1262845cb9496170ULL, 0xe0566b0152993755ULL, 0x50b7d51ec4f1335fULL, 0x6e13e4305da92e85ULL, 0xc3b21d3632a1a4b7ULL,
  0x08d4b1ea21f716e4ULL, 0x698f77ff2780030cULL, 0x2d408da0cd4f99a5ULL, 0x20d3a2b30a5d2f42ULL, 0xf9b4cbda11d0be7dULL,
  0xc1db9bbd17ab81a2ULL, 0xca5c6a0817552e55ULL, 0x0027f0147f8607e1ULL, 0x640b148d4196debeULL, 0x872afddab6256b34ULL,
  0x897bfef3059ebfb9ULL, 0x4f6a68a82a4a5ac4ULL, 0x4fbcf82d985ad795ULL, 0xc7f48d4d0da63a20ULL, 0x5f57a4b13f149538ULL,
  0x800120cc86dd71b6ULL, 0xdec9f560bf11654dULL, 0x6b0701acb08cd0c0ULL, 0xb24855510efb1ec3ULL, 0x72953b06a33540c0ULL,
  0x7bdc06cc45e0fa29ULL, 0x4ec8cad641f3e8deULL, 0x647cd8649b31bed9ULL, 0xc397a4d45877c5e3ULL, 0x6913daf03c3aba46ULL,
  0x18465f7555f5bdd2ULL, 0xc6926e5d2eaced44ULL, 0x0e423e1c87c461e9ULL, 0xfd29f3d6e7ca7c22ULL, 0x35916fc5e0088dd7ULL,
  0xffe26a6ec6fdb0c1ULL, 0x0893745d7cb2ad6bULL, 0x9d6ecd7b723e6a11ULL, 0xc6a9cff7df7329baULL, 0xc9b55100b70db2e2ULL,
  0x24ba74607de58ad8ULL, 0x742c150d0c188194ULL, 0x667e162901767a9fULL, 0xbefdfdef4556367eULL, 0xd913d9ecb9ba8bfcULL,
  0x97c427a831c36ef1ULL, 0x36c59456a8d8b5a8ULL, 0xb40ecccf2d891234ULL, 0x576f89562ce3ce99ULL, 0xb920d6aa5e6b9c2aULL,
  0x3ecc5f114a0bfdfbULL, 0xf4e16d3b8e2c86e2ULL, 0x84d4e9a9b4fcd1eeULL, 0xefc9352e61392f44ULL, 0x2138c8d91b0afc81ULL,
  0x6a4afbd81c2f84b4ULL, 0x538c994ecc2254dcULL, 0x552ad6c6c096190bULL, 0xb8701a649569605aULL, 0x26ee523f0f117f11ULL,
  0xb5f4f5cbfc2dbc34ULL, 0xeebc34cc5de8605eULL, 0xdd9b8e67ef3392b8ULL, 0x17c99b5861bc57e1ULL, 0xc68351103ed84871ULL,
  0xdddd1c2da118af46ULL, 0x2c21d7f359987ad9ULL, 0xc0549efa864ffc06ULL, 0x56ae79e536228922ULL, 0xad38dc9367aae855ULL,
  0x3826829be7caa40dULL, 0x51b133990ed7a948ULL, 0x0569f0b265a7887fULL, 0x974c8836d1f9b392ULL, 0x214a827b21cf98dcULL,
  0x9f405547dc3a74e1ULL, 0x42eb67df9dfe5fd4ULL, 0x5ea4677b7aacbaa2ULL, 0xf65523882b55ba41ULL, 0x086e59862a218347ULL,
  0x39e6e389d49ee540ULL, 0xfb49e956ffca0f1cULL, 0x8a59c52bfa94c5c1ULL, 0xd3cfc50fae5adb86ULL, 0xc5476243853b8621ULL,
  0x94792c8761107b4cULL, 0x2a1a2c8012bf4390ULL, 0x2688893c78e4c4a8ULL, 0x7bdbe5c23ac4eaf4ULL, 0x268a67f7bf920d2bULL,
  0xa365b1933d0b7cbdULL, 0xdc51a463dd27dde1ULL, 0x6919949a9529a828ULL, 0xce68b4ed09209f44ULL, 0xca984e638270237cULL,
  0x7e32b90f8ef5a7e7ULL, 0x561408f1212a9db5ULL, 0x4d7e6f5119a5abf9ULL, 0xb5d6df8261dd9602ULL, 0x36169f3ac4a1a283ULL,
  0x6ded727a8d39a9b8ULL, 0x825c326b5b2746edULL, 0x34007700d255f4fcULL, 0x4d59018071e0e13fULL, 0x89b295f364a8f1aeULL,
  0xa74b38fc4ceab2bbULL, 0x47270babc3a734baULL, 0x6052dd34f8563aebULL, 0x7e8a31bb365895b7ULL,
};
static unsigned long long __crtl_2opi_at(int bit) {        /* 64 bits from this one on */
  int w = bit >> 6, s = bit & 63;
  return s ? __crtl_2opi[w] << s | __crtl_2opi[w + 1] >> (64 - s) : __crtl_2opi[w];
}
/* x - k pi/2. Below 2^31 with pi/2 in three parts, the products exact; above,
   the product with the 256 bits of 2/pi that matter (Payne and Hanek). */
static long double __crtl_rempio2l(long double x, int *k) {
  union __crtl_ldbits u;
  unsigned __int128 a, b, c;
  unsigned long long w0, w1, w2, m;
  long double n, r;
  int s, q, neg;
  if (fabsl(x) < 0x1p31L) {
    n = __crtl_rintl(x * 0.636619772367581343075535053490057448L);
    *k = (int)((long long)n & 3);
    return ((x - n * 0xc.90fdaa2p-3L) - n * 0x2168c234p-63L) - n * 0xc.4c6628b80dc1cd1p-67L;
  }
  u.v = x; m = u.p.m; neg = u.p.e >> 15;
  s = 64 + (u.p.e & 0x7FFF) - 16383 - 65;       /* the bits before are multiples of four */
  a = (unsigned __int128)m * __crtl_2opi_at(s);
  b = (unsigned __int128)m * __crtl_2opi_at(s + 64);
  c = (unsigned __int128)m * __crtl_2opi_at(s + 128);
  c += (unsigned __int128)m * __crtl_2opi_at(s + 192) >> 64;
  w2 = (unsigned long long)c;
  c = (c >> 64) + (unsigned long long)b;
  w1 = (unsigned long long)c;
  w0 = (unsigned long long)a + (unsigned long long)(b >> 64) + (unsigned long long)(c >> 64);
  q = (int)(w0 >> 62);
  w0 = w0 << 2 | w1 >> 62; w1 = w1 << 2 | w2 >> 62; w2 <<= 2;
  s = 0;
  if (w0 >> 63) { w0 = ~w0; w1 = ~w1; w2 = ~w2; s = 1; q++; }
  r = ((long double)w0 + (long double)w1 * 0x1p-64L + (long double)w2 * 0x1p-128L) * 0x1p-64L;
  r *= 1.570796326794896619231321691639751442L;
  if (s) r = -r;
  *k = (neg ? -q : q) & 3;
  return neg ? -r : r;
}
static long double __crtl_sincosl(long double x, int k) {
  int q;
  if (!__crtl_finitel(x)) return (x - x) / (x - x);
  x = __crtl_rempio2l(x, &q);
  k += q;
  x = k & 1 ? __crtl_x87_cos(x) : __crtl_x87_sin(x);
  return k & 2 ? -x : x;
}
long double sinl(long double x) { return fabsl(x) < 0x1p-33L ? x : __crtl_sincosl(x, 0); }
long double cosl(long double x) { return __crtl_sincosl(x, 1); }
long double tanl(long double x) { return fabsl(x) < 0x1p-33L ? x : __crtl_sincosl(x, 0) / __crtl_sincosl(x, 1); }

long double atan2l(long double y, long double x) { return __crtl_x87_atan2(y, x); }
long double atanl(long double x) { return __crtl_x87_atan2(x, 1.0L); }
long double asinl(long double x) {
  if (fabsl(x) > 1) return (x - x) / (x - x);
  return fabsl(x) < 0x1p-33L ? x : __crtl_x87_atan2(x, sqrtl((1 - x) * (1 + x)));
}
long double acosl(long double x) {
  if (fabsl(x) > 1) return (x - x) / (x - x);
  return __crtl_x87_atan2(sqrtl((1 - x) * (1 + x)), x);
}

long double sinhl(long double x) {
  long double a = fabsl(x), t;
  if (x != x || a < 0x1p-33L || !__crtl_finitel(x)) return x;
  if (a > 50) { t = expl(a / 2); t = t / 2 * t; }
  else { t = expm1l(a); t = (t + t / (t + 1)) / 2; }
  return copysignl(t, x);
}
long double coshl(long double x) {
  long double t;
  x = fabsl(x);
  if (x > 50) { t = expl(x / 2); return t / 2 * t; }
  t = expl(x);
  return (t + 1 / t) / 2;
}
long double tanhl(long double x) {
  long double a = fabsl(x), t;
  if (x != x || a < 0x1p-33L) return x;
  if (a > 50) return copysignl(1.0L, x);
  t = expm1l(2 * a);
  return copysignl(t / (t + 2), x);
}
long double asinhl(long double x) {
  long double a = fabsl(x), t;
  if (x != x || a < 0x1p-33L || !__crtl_finitel(x)) return x;
  if (a > 0x1p33L) t = logl(a) + __CRTL_LN2;
  else t = log1pl(a + a * a / (1 + sqrtl(a * a + 1)));
  return copysignl(t, x);
}
long double acoshl(long double x) {
  if (x < 1) return (x - x) / (x - x);
  if (x > 0x1p33L) return logl(x) + __CRTL_LN2;
  x -= 1;
  return log1pl(x + sqrtl(2 * x + x * x));
}
long double atanhl(long double x) {
  long double a = fabsl(x);
  if (x != x || a < 0x1p-33L) return x;
  if (a > 1) return (x - x) / (x - x);
  if (a == 1) return x / 0.0L;
  return copysignl(log1pl(2 * a / (1 - a)) / 2, x);
}

/* erf, erfc and the gammas: a double's precision, a long double's range */
long double erfl(long double x) {
  return fabsl(x) < 0x1p-60L ? x * 1.128379167095512573896158903121545171L : (long double)erf((double)x);
}
long double erfcl(long double x) {
  long double h, s;
  if (!(x > 2.0L)) return erfc((double)x);
  if (x <= 26.0L) {                             /* the slope makes up for x's last bits */
    h = (double)x;
    return erfc((double)h) * (1 + expm1l((h - x) * (h + x)));
  }
  if (x > 110.0L) return 0.0L;
  h = __crtl_rintl(x * 0x1p20L) * 0x1p-20L;     /* h * h is exact */
  s = 1 / (2 * x * x);
  s = 1 - s * (1 - 3 * s * (1 - 5 * s * (1 - 7 * s * (1 - 9 * s * (1 - 11 * s * (1 - 13 * s))))));
  return expl(-h * h) * expl((h - x) * (h + x)) * s / (x * 1.772453850905516027298167483341145182L);
}
static long double __crtl_sinpil(long double x) {          /* sin(pi x), by the period */
  x -= 2 * __crtl_rintl(x / 2);
  if (fabsl(x) > 0.5L) x = copysignl(1.0L, x) - x;
  return sinl(3.141592653589793238462643383279502884L * x);
}
static long double __crtl_stirlingl(long double x) {       /* x > 170 */
  long double i = 1 / x, p = powl(x, x / 2 - 0.25L);       /* in halves: x^x alone overflows */
  long double s = 1 + i * (1.0L / 12 + i * (1.0L / 288 - i * (139.0L / 51840
                  + i * (571.0L / 2488320 - i * (163879.0L / 209018880)))));
  return 2.506628274631000502415765284811045253L * p * expl(-x) * p * s;
}
long double tgammal(long double x) {
  long double r;
  if (x != x) return x;
  if (x != 0 && fabsl(x) < 0x1p-66L) return 1 / x;
  if (x > 1760.0L) return __crtl_finitel(x) ? __CRTL_INFL : x;
  if (x > 170.0L) return __crtl_stirlingl(x);
  if (x >= -0.5L) return tgamma((double)x);
  if (truncl(x) == x) return (x - x) / (x - x);
  r = __crtl_sinpil(x);
  if (x < -1760.0L) return copysignl(0.0L, r);
  return 3.141592653589793238462643383279502884L / (r * (x < -169.0L ? __crtl_stirlingl(1 - x) : (long double)tgamma((double)(1 - x))));
}
long double lgammal(long double x) {
  long double r;
  if (x != 0 && fabsl(x) < 0x1p-66L) { signgam = x < 0 ? -1 : 1; return -logl(fabsl(x)); }
  if (x > 1000.0L) {
    signgam = 1;
    if (!__crtl_finitel(x)) return x;
    return x * (logl(x) - 1) - logl(x) / 2 + 0.918938533204672741780329736405617639L + 1 / (12 * x) - 1 / (360 * x * x * x);
  }
  if (x < -1000.0L && __crtl_finitel(x) && truncl(x) != x) {
    r = lgammal(-x);
    x *= __crtl_sinpil(x);
    signgam = x < 0 ? 1 : -1;
    return logl(3.141592653589793238462643383279502884L / fabsl(x)) - r;
  }
  return lgamma((double)x);
}
#elif !defined(__PXX_SYSTEM_MATH__)
/* a long double has a double's value on the other targets */
#define __CRTL_L1(f) long double f##l(long double x) { return f(x); }
#define __CRTL_L2(f) long double f##l(long double x, long double y) { return f(x, y); }
__CRTL_L1(sqrt) __CRTL_L1(fabs) __CRTL_L1(floor) __CRTL_L1(ceil) __CRTL_L1(round) __CRTL_L1(trunc)
__CRTL_L1(exp) __CRTL_L1(log) __CRTL_L1(log2) __CRTL_L1(log10) __CRTL_L1(sin) __CRTL_L1(cos) __CRTL_L1(tan)
__CRTL_L1(atan) __CRTL_L1(asin) __CRTL_L1(acos) __CRTL_L1(sinh) __CRTL_L1(cosh) __CRTL_L1(tanh)
__CRTL_L1(asinh) __CRTL_L1(acosh) __CRTL_L1(atanh) __CRTL_L1(cbrt) __CRTL_L1(exp2) __CRTL_L1(expm1)
__CRTL_L1(log1p) __CRTL_L1(logb) __CRTL_L1(erf) __CRTL_L1(erfc) __CRTL_L1(lgamma) __CRTL_L1(tgamma)
__CRTL_L1(rint) __CRTL_L1(nearbyint)
__CRTL_L2(fmod) __CRTL_L2(copysign) __CRTL_L2(pow) __CRTL_L2(atan2) __CRTL_L2(hypot) __CRTL_L2(fdim)
__CRTL_L2(fmax) __CRTL_L2(fmin) __CRTL_L2(remainder) __CRTL_L2(nextafter)
long double nexttowardl(long double x, long double y) { return nextafter(x, y); }
long double frexpl(long double x, int *e) { return frexp(x, e); }
long double fmal(long double x, long double y, long double z) { return fma(x, y, z); }
long double remquol(long double x, long double y, int *q) { return remquo(x, y, q); }
long double scalbnl(long double x, int e) { return ldexp(x, e); }
long double scalblnl(long double x, long e) { return scalbln(x, e); }
long double nanl(const char *tag) { return nan(tag); }
int ilogbl(long double x) { return ilogb(x); }
long lroundl(long double x) { return lround(x); }
long long llroundl(long double x) { return llround(x); }
long lrintl(long double x) { return lrint(x); }
long long llrintl(long double x) { return llrint(x); }
#endif
