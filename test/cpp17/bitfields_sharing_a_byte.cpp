// Consecutive bit-fields that share bytes: gcc vec.h's vec_prefix
// `unsigned m_alloc : 31; unsigned m_using_auto_storage : 1;`. The struct
// emitter rounded its position up to whole bytes after each bit-field, so
// the next one in the same byte was dropped from the C struct ("C: no
// member named m_using_auto_storage").
#include <stdio.h>

struct pfx { unsigned m_alloc : 31; unsigned m_using_auto_storage : 1; unsigned m_num; };
template <class T> struct V {
  pfx p;
  void init(unsigned a, unsigned u, unsigned n) { p.m_alloc = a; p.m_using_auto_storage = u; p.m_num = n; }
};

struct S1 {
  unsigned a : 5, b : 7, c : 20;
  unsigned short d : 3, e : 9;
  char f;
  unsigned g : 2, : 0, h : 6;
  unsigned long long i : 40, j : 30;
};

int main() {
  V<int> v;
  v.init(5, 1, 3);
  S1 s = {};
  s.a = 17; s.b = 99; s.c = 1000000; s.d = 5; s.e = 300; s.f = 7; s.g = 3; s.h = 33;
  s.i = 0x12345678ULL; s.j = 123456789;
  printf("%u %u %u %d\n", v.p.m_alloc, v.p.m_using_auto_storage, v.p.m_num, (int)sizeof(pfx));
  printf("%d %u %u %u %u %u %d %u %u %llu %llu\n", (int)sizeof s, s.a, s.b, s.c, s.d, s.e, s.f, s.g, s.h,
         (unsigned long long)s.i, (unsigned long long)s.j);
  return 0;
}
