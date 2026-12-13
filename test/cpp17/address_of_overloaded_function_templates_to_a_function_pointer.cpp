// googletest 1.15's MatcherBase::GetVTable:
//   static constexpr VTable kVTable = {&MatchAndExplainImpl<P>, ...};
// with two static member templates MatchAndExplainImpl<P> told apart by
// SFINAE on their trailing return types. &f<P> of an overload set of
// templates was never resolved against the target type: the bare name
// reached the C stage ("undeclared identifier"). An instance's member
// templates (C2<int>::A<P>) were skipped, and deducing one from the target
// left its trailing decltype unevaluated.
#include <stdio.h>
struct L { int s; int *stream () { return &s; } };
struct EqM { bool MatchAndExplain (int v, L *) const { return v == 3; } };
struct StM { bool MatchAndExplain (int v, int *) const { return v == 4; } };
template <class T> struct MB {
  struct VT { bool (*mae) (const MB &, const T &, L *); int k; };
  template <class P> static auto Impl (const MB &, const T &v, L *l) -> decltype (P ().MatchAndExplain (v, l->stream ())) { return P ().MatchAndExplain (v, l->stream ()); }
  template <class P> static auto Impl (const MB &, const T &v, L *l) -> decltype (P ().MatchAndExplain (v, l)) { return P ().MatchAndExplain (v, l); }
  template <class P> const VT *Get () { static constexpr VT vt = {&Impl<P>, 1}; return &vt; }
};
template <class P> static bool A (const int &v, L *l) { return P ().MatchAndExplain (v, l); }
template <class P> static bool A (const int &, int) { return false; }
struct C1 {
  template <class P> static bool A (const int &v, L *l) { return P ().MatchAndExplain (v, l); }
  template <class P> static bool A (const int &, int) { return false; }
};
template <class T> struct C2 {
  template <class P> static bool A (const C2 &, const T &v, L *l) { return P ().MatchAndExplain (v, l); }
  template <class P> static bool A (const C2 &, const T &, int) { return false; }
};
int main () {
  MB<int> m; L l {0}; C2<int> c;
  bool (*f) (const int &, L *) = &A<EqM>;
  bool (*g) (const int &, L *) = &C1::A<EqM>;
  bool (*h) (const C2<int> &, const int &, L *) = &C2<int>::A<EqM>;
  bool (*k) (const MB<int> &, const int &, L *) = &MB<int>::Impl<StM>;
  printf ("%d %d %d %d %d %d %d\n", m.Get<EqM> ()->mae (m, 3, &l), m.Get<StM> ()->mae (m, 4, &l),
          m.Get<EqM> ()->mae (m, 2, &l), f (3, &l), g (3, &l), h (c, 3, &l), k (m, 4, &l));
}
