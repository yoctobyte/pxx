// equal to g++: choosing a user-defined conversion, a non-template
// constructor beats a template one that converts as well (gcc real.h
// format_helper, dfp.cc:352), and between two template constructors the
// more specialized wins (gcc poly-int.h poly_int(const poly_int<N, Ca> &)
// over poly_int(const Cs &...): poly_uint16 to poly_uint64)
#include <stdio.h>
struct real_format { int b; };
class format_helper
{
public:
  format_helper (const real_format *format) : m_format (format) {}
  template<typename T> format_helper (const T &);
  const real_format *operator-> () const { return m_format; }
  const real_format *m_format;
};
template<typename T> inline format_helper::format_helper (const T &m) : m_format (0) { }
static int f3 (int *to, const char *s, format_helper fmt) { return fmt->b; }
static int g1 (int *to, const real_format *fmt) { return f3 (to, "x", fmt); }
template<unsigned int N, typename C>
struct poly_int
{
  poly_int () = default;
  poly_int (const poly_int &) = default;
  template<typename Ca> poly_int (const poly_int<N, Ca> &a) : c (a.c + 1000) { }
  template<typename ...Cs> constexpr poly_int (const Cs &...cs) : c (sizeof... (cs)) { }
  C c;
};
typedef poly_int<1, unsigned short> pu16;
typedef poly_int<1, unsigned long> pu64;
static unsigned long off (unsigned int r, pu64 o) { return r + o.c; }
int main ()
{
  const real_format r = { 10 }; int x;
  pu16 b; b.c = 7;
  printf ("%d %d %lu\n", g1 (&x, &r), f3 (&x, "y", &r), off (1, b));
  return 0;
}
