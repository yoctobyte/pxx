// An array element that is an aggregate with one member takes a scalar
// by brace elision ([dcl.init.aggr]/16): ArrS<OA> {{5}} makes x[0] OA {5}
// ("no constructor of `OA` takes int"). In a SFINAE probe a
// copy-initialized element takes no explicit constructor. libstdc++'s
// variant asks _Arr<_Ti>{{declval<_Tp> ()}} of each alternative.
#include <cstdio>
template <typename T> T &&dv ();
template <typename...> using vd = void;
template <typename T> using ArrA = T[1];
template <typename T> struct ArrS { T x[1]; };
template <typename T, typename U, typename = void> struct canA { enum { v = 0 }; };
template <typename T, typename U> struct canA<T, U, vd<decltype (ArrA<T> {{dv<U> ()}})>> { enum { v = 1 }; };
template <typename T, typename U, typename = void> struct canS { enum { v = 0 }; };
template <typename T, typename U> struct canS<T, U, vd<decltype (ArrS<T> {{dv<U> ()}})>> { enum { v = 1 }; };
struct OU {}; struct OA { int pid; };
struct E { explicit E (int); };
int main () {
  std::printf ("%d %d %d %d %d %d %d %d\n", (int) canA<OU, OU>::v, (int) canS<OA, int>::v, (int) canS<int, int>::v,
    (int) canS<int, double>::v, (int) canS<OU, int>::v, (int) canA<int, int>::v, (int) canA<int, long>::v, (int) canS<E, int>::v);
  ArrS<OA> s{{5}}; ArrS<int> t{{7}};
  std::printf ("%d %d\n", s.x[0].pid, t.x[0]);
  return 0;
}
