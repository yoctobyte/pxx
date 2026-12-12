// A member typedef of a class template whose template-id has a value
// argument written as an expression over the template's parameters
// (`typedef ic<bool, sizeof(T) == 4> L`, or through a static member):
// named through a concrete specialization (M<int>::L) it is the
// instance's type, ic<bool, true>, not the pattern's ic<bool, sizeof(T) == 4>.
// pxx took the pattern's: same<> said 0 and f(M<int>::L) mangled with T.
#include <cstdio>

template <class T, T v> struct ic { static constexpr T value = v; };
template <class A, class B> struct same { static constexpr bool value = false; };
template <class A> struct same<A, A> { static constexpr bool value = true; };

template <class T> struct M {
  static constexpr bool local = sizeof(T) == 4;
  typedef ic<bool, local> L;                  // through a static member
  typedef ic<int, sizeof(T) * 2> W;           // an expression of T
  typedef const ic<bool, !local> *P;          // under a pointer
};

template <class T> struct U {
  static constexpr int r = same<typename M<int>::L, ic<bool, true>>::value;
  int g() { return same<M<int>::W, ic<int, 8>>::value; }
};

int pick(ic<bool, true>) { return 1; }
int pick(ic<bool, false>) { return 2; }
int take(M<char>::W) { return 3; }            // ic<int, 2>

int main() {
  U<char> u;
  M<int>::P p = nullptr;
  printf("%d %d %d %d %d %d %d %d\n",
         (int)same<M<int>::L, ic<bool, true>>::value,
         (int)same<M<char>::L, ic<bool, false>>::value,
         (int)same<M<int>::P, const ic<bool, false> *>::value,
         U<long>::r, u.g(),
         pick(M<int>::L()), pick(M<short>::L()),
         take(ic<int, 2>()) + (p == nullptr));
  return 0;
}
