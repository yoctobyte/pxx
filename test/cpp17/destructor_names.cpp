// p->~T() in templates, equal to g++: a class's declared destructor runs,
// a scalar's pseudo-destructor does nothing; and libstdc++'s
// is_destructible detection, decltype(((T*)0)->~T()) as a default template
// argument of a static member template of a base
#include <stdio.h>
#include <new>
struct yes { static const int value = 1; };
struct no { static const int value = 0; };
struct impl {
  template <typename T, typename = decltype(((T *)0)->~T())> static yes test(int);
  template <typename> static no test(...);
};
template <typename T> struct is_d : public impl { using type = decltype(test<T>(0)); };
struct S { int a; };
struct K { int v; K(int x) : v(x) { } ~K() { printf("~K %d\n", v); } };
template <typename T> void kill(T *p) { p->~T(); }
int main() {
  is_d<S>::type a; is_d<int>::type b; is_d<K>::type c;
  printf("%d %d %d\n", a.value, b.value, c.value);
  alignas(K) char buf[sizeof(K)];
  K *k = new (buf) K(7);
  kill(k);
  int i = 3;
  kill(&i);
  printf("%d\n", i);
  return 0;
}
