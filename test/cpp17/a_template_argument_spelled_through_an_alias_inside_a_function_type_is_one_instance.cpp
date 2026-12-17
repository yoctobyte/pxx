// A template argument that is a compound type with an alias template's
// specialization inside it (identity_t<int> (), googletest's MOCK_METHOD
// signature spelling) names the same instance as the type written without
// the alias. Each spelling made its own instance of Spec<F>, so returning
// one where the other was expected found no copy or move constructor: "no
// viable function for a call to MockSpec" at every MOCK_METHOD (fmt's
// core-test and ostream-test).
#include <cstdio>
#include <type_traits>
template <typename T> using identity_t = T;
template <typename F> struct Spec { int v; Spec (int *p, int k) : v (*p + k) {} };
template <typename F> struct Mocker { int base = 40; Spec<F> With () { return Spec<F> (&base, 2); } };
struct M1 {
  mutable Mocker<identity_t<int> ()> mk;
  Spec<identity_t<int> ()> g () { return mk.With (); }
  Spec<identity_t<int> ()> h () const { return const_cast<M1 *> (this)->g (); }
};
template <typename F> struct Tag { static int n; };
template <typename F> int Tag<F>::n = 0;
int main () {
  M1 a;
  Spec<int ()> s = a.h ();
  Tag<identity_t<int> (identity_t<char> *)>::n = 5;
  std::printf ("%d %d %d %d\n", s.v, Tag<int (char *)>::n,
               (int) std::is_same<Spec<identity_t<long> (int, identity_t<short>)>, Spec<long (int, short)>>::value,
               (int) std::is_same<Tag<const identity_t<int> &>, Tag<const int &>>::value);
}
