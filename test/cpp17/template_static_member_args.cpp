// equal to g++:
// - a class template's static member as a non-type template argument of
//   one of its member typedefs (std::function's _Local_storage), whose
//   initializer takes sizeof of the template's argument while parsing
// - __has_trivial_destructor, also in a template
//   through __bool_constant<__has_trivial_destructor(T)>
#include <stdio.h>
template <typename T, T v> struct ic { static constexpr T value = v; };
template <typename F> struct M {
  static const bool local = sizeof(F) <= 16;
  using L = ic<bool, local>;
  typedef ic<bool, local> L2;
  static int run() { return L::value * 10 + L2::value; }
};
struct Small { int k; };
struct Large { char c[64]; };
struct K { ~K() { } };
struct P { int a; };
struct H { K k; };
struct V { virtual ~V() { } };
template <class T> int triv() { return ic<bool, __has_trivial_destructor(T)>::value; }
int main() {
  printf("%d %d %d\n", M<Small>::run(), M<Large>::run(), (int)M<Small>::L::value);
  printf("%d %d %d %d %d\n", (int)__has_trivial_destructor(int), (int)__has_trivial_destructor(K),
         (int)__has_trivial_destructor(P), (int)__has_trivial_destructor(H), (int)__has_trivial_destructor(V));
  printf("%d %d %d\n", triv<int>(), triv<K>(), triv<P>());
  return 0;
}
