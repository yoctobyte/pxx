// equal to g++: (1) a class whose own operator= takes another type keeps the
// implicit copy assignment (libstdc++ ostreambuf_iterator, num_put::do_put's
// `__s = _M_insert_int(...)`); a by-value operator=(X) is a user copy
// assignment. (2) a class template instance's vtable is this unit's whether
// its key function is defined out of line in the pattern or in the class.
// (3) a pure virtual is called through the vptr (gcc symbol-summary.h)
#include <stdio.h>
template<typename C> struct obi {
  int *p;
  obi (int *q) : p (q) { }
  obi &operator= (C c) { *p += c; return *this; }
};
struct nt { int *p; nt (int *q) : p (q) { } nt &operator= (char c) { *p += c; return *this; } };
struct bv { int v; bv (int x) : v (x) { } bv &operator= (bv o) { v = o.v * 10; return *this; } };
template<typename T> struct A {
  int put (int s) const { return do_put (s, true); }
  virtual int do_put (int s, bool v) const;
  virtual int do_put (int s, long v) const { return s + 100; }
};
template<typename T> int A<T>::do_put (int s, bool v) const { return s + 1; }
template <class T> class fsb { public: virtual ~fsb () {} int alloc () { return is_ggc () ? 1 : 2; } virtual bool is_ggc () { return false; } };
struct fs : fsb<int> { bool m; fs (bool g) : m (g) {} bool is_ggc () override { return m; } };
template <class T> class psb { public: virtual ~psb () {} int alloc () { return is_ggc () ? 1 : 2; } virtual bool is_ggc () = 0; };
struct ps : psb<int> { bool m; ps (bool g) : m (g) {} bool is_ggc () override { return m; } };
int main () {
  int x = 1, y = 2;
  obi<char> a (&x), b (&y);
  a = b; a = (char) 3;
  nt c (&x), d (&y);
  c = d; c = (char) 4;
  bv e (1), f (2); e = f;
  A<char> g;
  fs h (true), i (false);
  ps j (true), k (false);
  printf ("%d %d %d %d\n", x, y, e.v, g.put (41));
  printf ("%d %d %d %d\n", h.alloc (), i.alloc (), j.alloc (), k.alloc ());
  return 0;
}
