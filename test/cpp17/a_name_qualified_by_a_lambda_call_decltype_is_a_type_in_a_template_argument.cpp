// X::name, X an alias of decltype (lambda ()), is a type in a template
// argument: the parser cannot type the lambda call (its return type comes
// from the body), took X::ct for a value, and is_same<...> was 0.
#include <cstdio>
#include <type_traits>
struct G { using ct = int; };
int main () {
  auto h = [] { struct L4 { using ct = int; }; return L4 (); };
  auto k = [] { return G (); };
  auto x = h ();
  using H1 = decltype (x);
  using H2 = decltype (h ());
  using K = decltype (k ());
  std::printf ("%d %d %d\n", (int) std::is_same<H1::ct, int>::value, (int) std::is_same<H2::ct, int>::value, (int) std::is_same<K::ct, int>::value);
}
