// T (&x).walk (...) and T (&x).f()->g() at the start of a statement are a
// functional cast and a call (gcc ipa-prop.cc: analysis_dom_walker
// (&fbi).walk (...)), while T (*fp) (int), T (&r)[2] and T (*p) = ... declare.
#include <stdio.h>
struct W { int *p; W(int *q) : p(q) {} int walk(int k) { return *p + k; } W *self() { return this; } };
int g(int) { return 3; }
int main() { int x = 40, arr[2] = {1, 2}; int r = 0;
  r += W (&x).walk (2);
  r += W (&x).self()->walk(0);
  int (*fp) (int) = g; int (&ra)[2] = arr; int (*pa) = &x;
  printf("%d %d %d %d\n", r, fp(1), ra[1], *pa); }
