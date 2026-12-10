// A qualified call to a static member function of another class inside a
// captureless lambda in a member function (gcc constraint-manager.cc:
// bounded_range::cmp (br1, br2) in bounded_ranges::canonicalize) needs no
// this. Calls of own and base non-static members still get one.
#include <stdio.h>
struct R { int v; static int cmp(const R &a, const R &b) { return a.v - b.v; } };
struct Rs { R a, b; static int cmp(const Rs *x, const Rs *y) { return 0; } int go() { auto f = [](const void *p, const void *q) -> int { return R::cmp(*(const R *)p, *(const R *)q); }; return f(&a, &b); } };
struct Base { int k = 4; int get() const { return k; } static int twice(int x) { return 2 * x; } };
struct Der : Base { int run() { auto g = [this] { return get() + twice(1); }; return g() + get(); } };
int main() { Rs s{{5}, {2}}; Der d; printf("%d %d\n", s.go(), d.run()); }
