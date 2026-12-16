// A static data member defined out of class: its initializer looks names
// up in the class first (`Info::Pre`, a nested class's enumerator), and
// in a class template the definition's initializer gives the instance's
// array its bound. pxx parsed the initializer where the definition is
// written ("`Info` is not a namespace or class"), and Q<int>::Arr stayed
// `const int[]`, sizeof one element. llvm ItaniumDemangle.h's operator
// table `Ops[] = { {"aN", OperatorInfo::Binary, ...}, ... }` and its
// NumOps = sizeof (Ops) / sizeof (Ops[0]) (reported by frank).
#include <cstdio>
namespace sm {
struct P {
  struct Info { enum Kind { Bin, Pre }; int k; };
  static const int Two;
  static const int Arr[];
  static const int N;
};
const int P::Two = Info::Pre + 1;
const int P::Arr[] = { Info::Pre + 2, Two, 7 };
const int P::N = sizeof (Arr) / sizeof (Arr[0]);
template <typename D, typename A> struct Q {
  struct Info { enum Kind { Bin, Pre }; const char *e; Kind k; };
  static const Info Ops[];
  static const int N;
  int kind (int i) const { return Ops[i].k; }
  int n () const { return sizeof (Ops) / sizeof (Info); }
};
template <typename D, typename A>
const typename Q<D, A>::Info Q<D, A>::Ops[] = { {"aN", Info::Bin}, {"ad", Info::Pre}, {"aa", Info::Bin} };
template <typename D, typename A> const int Q<D, A>::N = sizeof (Ops) / sizeof (Ops[0]);
int run () {
  Q<int, char> q;
  std::printf ("%d %d %d %d %d\n", P::Two, P::Arr[0], P::Arr[1], P::N, (int) (sizeof (P::Arr) / sizeof (int)));
  std::printf ("%d %d %d %d %s\n", q.kind (0), q.kind (1), Q<int, char>::N, q.n (), Q<int, char>::Ops[2].e);
  return 0;
}
}
int main () { return sm::run (); }
