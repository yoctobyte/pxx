// A const reference bound to a bit-field binds a temporary holding its
// value ([dcl.init.ref]); a bit-field has no address. pxx passed the address
// of the word holding it, so the callee read the neighbouring bits too. gcc's
// layout_type builds poly_int (TYPE_PRECISION (type)) through a
// `const unsigned &` constructor, with the 16-bit mode stored in the same
// word: in pxx-built cc1 every integer type got VOIDmode.
#include <cstdio>

struct type_common
{
  unsigned uid;
  unsigned mode : 16;
  unsigned precision : 16;
};

struct poly
{
  unsigned long coeffs[1];
  template<typename T> poly (const T &c) : coeffs { c } { }
};

static unsigned long twice (const unsigned &v) { return v * 2ul; }

int main ()
{
  type_common t;
  t.uid = 3;
  t.mode = 18;
  t.precision = 64;
  poly p (t.precision);
  type_common *tp = &t;
  unsigned long w = twice (tp->precision) + twice (t.mode);
  const unsigned &r = t.precision;
  std::printf ("%lu %lu %u %u %u\n", p.coeffs[0], w, r, t.mode, t.precision);
  return 0;
}
