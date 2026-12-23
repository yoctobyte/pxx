// `template <T N> void set (typename HT::template L<N>::P)` in a class
// template S<T>: N's type is the class's parameter. Cloning the signature
// into S<E>'s instance met L<N> with N bound to nothing, and the check of
// unfolded template arguments called it "not a constant pxx can evaluate:
// an unbound template parameter N" (llvm's PointerSumType::set)
#include <cstdio>
template <class T> struct H {
  template <T N> struct L { using P = int *; static int tag () { return (int) N; } };
};
template <class T> struct S {
  using HT = H<T>;
  template <T N> void set (typename HT::template L<N>::P p) { v = *p + HT::template L<N>::tag (); }
  template <T N> static S make (typename HT::template L<N>::P p) { S s; s.template set<N> (p); return s; }
  int v = 0;
};
enum E { A = 1, B = 2 };
int main () {
  S<E> s; int x = 40;
  s.set<B> (&x);
  S<int> t; t.set<3> (&x);
  S<E> u = S<E>::make<A> (&x);
  std::printf ("%d %d %d\n", s.v, t.v, u.v);
}
