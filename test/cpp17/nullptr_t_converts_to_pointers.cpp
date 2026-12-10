// equal to g++: decltype(nullptr) is nullptr_t at once, and a nullptr_t value
// converts to any pointer, also in the traits (make_pair (nullptr, nullptr)
// into std::pair<A *, B *>, gcc crc-verification.cc)
#include <utility>
#include <type_traits>
#include <stdio.h>
struct A { int a; }; struct B { int b; };
std::pair <A *, B *> g () { return std::make_pair (nullptr, nullptr); }
int main () { auto s = g ();
  printf ("%d %d %d\n", s.first == nullptr, (int) std::is_constructible <A *, std::nullptr_t &&>::value, (int) std::is_convertible <std::nullptr_t &&, A *>::value); return 0; }
