// equal to g++: a conditional with a class operand converts the other operand
// to it when only that way works ([expr.cond]/4): gcc calls.cc
// `poly_int64 size = (empty ? 0 : GET_MODE_SIZE (mode))`, 0 as a poly_uint16
#include <stdio.h>
template <unsigned N, typename C>
struct poly { C c[N]; poly () = default; template <typename Ca> poly (const poly <N, Ca> &a) { for (unsigned i = 0; i < N; i++) c[i] = a.c[i]; } template <typename... Cs> poly (const Cs &...cs) : c { C (cs)... } { } };
typedef poly <1, long> p64;
typedef poly <1, unsigned short> pu16;
static pu16 size_of (int m) { return pu16 (m * 4); }
struct R { pu16 sz; };
int main (int argc, char **) {
  p64 a = (argc > 5 ? 0 : size_of (3));
  pu16 w = size_of (2);
  p64 a2 = (argc < 5 ? size_of (6) : 0);
  long b = (argc > 5 ? 1 : (argc ? 7 : 8));
  R r; r.sz = size_of (5); R *rp = &r;
  pu16 v = argc > 5 ? pu16 (1) : rp->sz;
  printf ("%ld %u %ld %u %ld\n", a.c[0], w.c[0], b, v.c[0], a2.c[0]);
  return 0;
}
