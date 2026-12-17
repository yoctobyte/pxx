// A call's arguments convert by the call's own overload resolution even
// when preparing the callee's return type (a class template instance
// with a default argument and a decltype (declval ...) base) resolves
// other calls first. Not the exact trigger, which was not reduced (llvm
// DirectedGraphTest's scc_begin (&DG) under make_range in a range-for,
// a compiler segfault); the shape it came from.
#include <cstdio>
#include <utility>
struct S { S(const char *p) : p(p) {} const char *p; };
template <class T> struct Traits { using R = T; static R get(T v) { return v; } };
template <class D, class R> struct Facade { using ref = R; };
template <class T, class GT = Traits<T>>
struct It : Facade<It<T, GT>, decltype(std::declval<typename GT::R &>() + 1)> {
  int n;
  static It begin(const T &g) { It r; r.n = (int)GT::get(g); return r; }
};
template <class T> It<T> begin1(const T &g) { return It<T>::begin(g); }
template <class T> int take(It<T> i, S s) { return i.n + (s.p[0] == 'x'); }
int main() { std::printf("%d\n", take(begin1(5), "x")); }
