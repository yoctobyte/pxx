// equal to g++: an initializer_list held by a variable of static storage
// (gcc cp/parser.cc's `static auto alist = { "noreturn", ... }`) keeps its
// backing array alive after the function returns ([dcl.init.list]/6); class
// elements are built in place.
#include <stdio.h>
#include <string.h>
#include <string>
#include <initializer_list>
static int check (const char *name) {
  static auto alist = { "noreturn", "deprecated", "nodiscard", "maybe_unused" };
  int n = 0;
  for (const auto &a : alist) { if (strcmp (a, name) == 0) return n; n++; }
  return -1;
}
static size_t words () {
  static std::initializer_list<std::string> w = { "alpha", "a much longer string than fits inline" };
  size_t s = 0;
  for (const auto &x : w) s += x.size ();
  return s;
}
static auto glist = { 10, 20, 30 };
static int clobber (int d) { volatile char buf[512]; for (int i = 0; i < 512; i++) buf[i] = (char) (i * 7 + d); return buf[d % 512]; }
int main () {
  int a = check ("nodiscard");
  clobber (3);
  int b = check ("maybe_unused");
  clobber (5);
  size_t w1 = words ();
  clobber (9);
  size_t w2 = words ();
  int g = 0;
  for (int x : glist) g += x;
  printf ("%d %d %d %zu %zu %d\n", a, b, check ("x"), w1, w2, g);
  return 0;
}
