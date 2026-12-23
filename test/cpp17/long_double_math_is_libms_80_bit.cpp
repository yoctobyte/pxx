// complex<long double> math is libm's cabsl, csqrtl, cexpl, ...: the argument
// in memory, the result in st0 and st1, at 80 bits. And the real functions of
// a long double are libm's sinl, powl, ..., not the double ones.
#include <cmath>
#include <complex>
#include <cstdio>
#include <limits>
typedef long double L;
typedef std::complex<L> C;
static void show (const char *what, C v) { std::printf ("%-6s %.18Lg %.18Lg\n", what, v.real (), v.imag ()); }
static void one (const char *what, L v) { std::printf ("%-10s %.18Lg\n", what, v); }
int main () {
  C z (3, -4), w (0.5L, 0.1L);
  one ("abs", std::abs (z)); one ("arg", std::arg (z)); one ("norm", std::norm (w));
  show ("mul", z * w); show ("div", z / w); show ("add", z + w); show ("sqrt", std::sqrt (z)); show ("exp", std::exp (w));
  show ("log", std::log (z)); show ("pow", std::pow (z, w)); show ("powr", std::pow (z, 0.3L)); show ("sin", std::sin (w));
  show ("cosh", std::cosh (w)); show ("tan", std::tan (w)); show ("asin", std::asin (w)); show ("atanh", std::atanh (w));
  show ("proj", std::proj (z)); show ("conj", std::conj (w)); show ("polar", std::polar (2.0L, 0.1L));
  L x = 0.7L, y = 1.3L; int e; L ip;
  one ("sin", std::sin (x)); one ("cos", std::cos (x)); one ("exp", std::exp (x)); one ("log", std::log (x)); one ("log2", std::log2 (x));
  one ("pow", std::pow (x, y)); one ("atan2", std::atan2 (x, y)); one ("sqrt", std::sqrt (x)); one ("cbrt", std::cbrt (x));
  one ("hypot", std::hypot (x, y)); one ("fmod", std::fmod (y, x)); one ("floor", std::floor (-x)); one ("ceil", std::ceil (x));
  one ("round", std::round (y)); one ("trunc", std::trunc (y)); one ("tgamma", std::tgamma (y)); one ("erf", std::erf (x));
  one ("frexp", std::frexp (y * 100, &e)); one ("modf", std::modf (y, &ip)); one ("ldexp", std::ldexp (y, 16000)); one ("fabs", std::fabs (-x));
  one ("nextafter", std::nextafter (1.0L, 2.0L) - 1.0L); one ("abs", std::abs (-y)); one ("fma", std::fma (x, y, 1e-19L)); one ("copysign", std::copysign (x, -1.0L));
  one ("max", std::numeric_limits<L>::max ()); one ("min", std::numeric_limits<L>::min ()); one ("eps", std::numeric_limits<L>::epsilon ()); one ("denorm", std::numeric_limits<L>::denorm_min ());
  std::printf ("%d %d %d %d %d\n", e, std::isinf (std::numeric_limits<L>::max ()), std::isnan (x), std::isfinite (std::numeric_limits<L>::max ()), std::signbit (-x));
  constexpr L third = 1.0L / 3; one ("constexpr", third);
  static_assert (std::numeric_limits<L>::digits == 64, "");
  return 0;
}
