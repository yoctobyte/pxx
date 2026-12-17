// new T[n] () and new T[n] {} value-initialize every element: zero for
// scalars and aggregates, zero then the implicit constructor for a class
// whose default constructor is not user-provided. A plain new T[n] leaves
// them indeterminate, so only the value-initialized forms are checked.
#include <cstdio>
#include <cstring>
#include <cstdint>
struct P { int a; double b; };
struct C { int x = 7; int y; };
template <class T> T *make(unsigned n) { return new T[n](); }
template <class T> T *dirty_then(T *(*mk)(unsigned), unsigned n) {
  char *d = new char[n * sizeof(T)];
  std::memset(d, 0x5a, n * sizeof(T));
  delete[] d;
  return mk(n);
}
static uint64_t *mk_u64(unsigned n) { return new uint64_t[n](); }
static int *mk_int(unsigned n) { return new int[n]{}; }
static P *mk_p(unsigned n) { return new P[n](); }
static C *mk_c(unsigned n) { return new C[n](); }
static int (*mk_fixed(unsigned))[4] { return new int[1][4](); }
int main() {
  unsigned n = 4;
  uint64_t *a = dirty_then<uint64_t>(mk_u64, n);
  int *b = dirty_then<int>(mk_int, n);
  P *c = dirty_then<P>(mk_p, n);
  C *e = dirty_then<C>(mk_c, n);
  double *f = dirty_then<double>(make<double>, n);
  unsigned long s = 0;
  for (unsigned i = 0; i < n; i++)
    s += (a[i] != 0) + (b[i] != 0) + (c[i].a != 0) + (c[i].b != 0) + (e[i].y != 0) + (e[i].x != 7) + (f[i] != 0);
  int (*g)[4] = mk_fixed(0);
  for (int i = 0; i < 4; i++) s += (g[0][i] != 0);
  std::printf("nonzero %lu\n", s);
  delete[] a; delete[] b; delete[] c; delete[] e; delete[] f; delete[] g;
  return 0;
}
