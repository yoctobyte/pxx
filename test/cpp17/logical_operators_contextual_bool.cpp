// equal to g++: !, && and || on a class with only an explicit operator bool
// take the built-in operator, contextually converting (gcc_assert (rc) on a
// std::unique_ptr, gcc analyzer/diagnostic-manager.cc)
#include <stdio.h>
#include <memory>
struct B { int v; explicit operator bool () const { return v != 0; } };
template <typename T> struct W { T x; };
template <typename T> bool operator! (const W<T> &w) { return true; }
int main () {
  std::unique_ptr<int> rc (new int (3)), z;
  B b = { 0 }, c = { 2 };
  printf ("%d %d %d %d %d\n", !rc, !z, !b, b || c, c && !b);
  return 0;
}
