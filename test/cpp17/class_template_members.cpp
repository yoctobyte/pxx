// Members of class templates, end to end against g++ (workstream B):
// out-of-line member templates and members with typename return types,
// defaults carried from the class, constructor templates, member
// templates of instances, instance enumerators, bool explicit specializations.
#include <stdio.h>

template <class C> struct Os {
  template <class V> Os &ins(V v);
  Os &put(int n) { return ins(static_cast<long>(n)); }
};
template <class C> template <class V> Os<C> &Os<C>::ins(V v) {
  printf("ins %ld %d\n", (long)v, (int)sizeof(C));
  return *this;
}

template <class C> struct tr {
  typedef C ct;
  static ct *cp(ct *a, const ct *b, int n);
};
template <class C> typename tr<C>::ct *tr<C>::cp(ct *a, const ct *b, int n) {
  for (int i = 0; i < n; i++) a[i] = b[i];
  return a;
}

template <class A> struct at { typedef unsigned long size_type; };
template <class C, class A = int> struct bs {
  typedef at<A> trait;
  typedef typename trait::size_type size_type;
  const C *p;
  template <class = A> bs(const C *s, const A &a = A()) : p(s) { (void)a; }
  template <class T> explicit bs(const T &t, const A &a = A()) : p(0) { (void)t; (void)a; }
  template <class Q> bs(const C *s, Q, Q) : p(s + 1) {}
  size_type cp(C *s, size_type n, size_type pos = 0) const;
  int f(int a, int b = 5) const;
};
template <class C, class A> typename bs<C, A>::size_type bs<C, A>::cp(C *s, size_type n, size_type pos) const {
  return n * 10 + pos + (s ? 0 : 100);
}
template <class C, class A> int bs<C, A>::f(int a, int b) const { return a * 10 + b; }

struct D { const char *g; bs<char> get() const { return g; } };

template <class T> struct w { enum { width = sizeof(T) * 8, next }; };
template <class T> struct tw { static const int dg = w<T>::width - 1; };

template <bool> struct cn { static const int v = 0; };
template <> struct cn<true> { static const int v = 1; };

int main() {
  Os<char> o;
  o.put(42).ins(7L);
  Os<double>().ins('x');
  char x[3] = {0};
  tr<char>::cp(x, "ab", 2);
  printf("cp %s\n", x);
  bs<char> b("hi");
  printf("bs %s %lu %lu %d %d\n", b.p, b.cp(0, 3), b.cp(x, 3, 4), b.f(1), b.f(1, 2));
  bs<char> b2("xyz", 1, 2);
  D d{"ret"};
  printf("ctor %s %s %s\n", b2.p, d.get().p, bs<char>(d.g).p);
  printf("enum %d %d %d %d\n", (int)w<long>::width, (int)w<char>::width, (int)w<short>::next, tw<long>::dg);
  printf("spec %d %d\n", cn<true>::v, cn<false>::v);
  return 0;
}
