// equal to g++: a braced list initializes a std::initializer_list variable itself, and
// `auto l = {...}` deduces std::initializer_list<E> (gcc cp/parser.cc's static auto alist).
#include <initializer_list>
#include <stdio.h>
int main () {
  auto l = { 1, 2, 3 };
  std::initializer_list<int> m = { 4, 5 };
  int n = 0;
  for (int v : m) n += v;
  printf ("%d %zu\n", n, l.size ());
  for (int v : l) n += v;
  printf ("%d\n", n);
  return 0;
}
