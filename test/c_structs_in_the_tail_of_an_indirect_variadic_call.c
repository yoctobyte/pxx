#include <stdio.h>
#include <stdarg.h>
struct A { int x, y; }; struct B { double d; long l; }; struct D { long v[4]; };
static void f(int n, ...) { va_list ap; va_start(ap, n);
  if (n == 1) { struct A a = va_arg(ap, struct A); printf("A %d %d\n", a.x, a.y); }
  if (n == 2) { struct B a = va_arg(ap, struct B); printf("B %g %ld\n", a.d, a.l); }
  if (n == 3) { struct D a = va_arg(ap, struct D); printf("D %ld %ld\n", a.v[0], a.v[3]); }
  if (n == 4) { int i = va_arg(ap, int); struct A a = va_arg(ap, struct A); double d = va_arg(ap, double); printf("M %d %d %d %g\n", i, a.x, a.y, d); } va_end(ap); }
struct O { void (*log)(int, ...); } o = {f};
int main(void) { struct A a = {1, 2}; struct B b = {2.5, 7}; struct D d = {{1, 2, 3, 4}}; void (*p)(int, ...) = f;
f(1, a); f(2, b); f(3, d); f(4, 9, a, 1.5); p(1, a); p(2, b); p(3, d); p(4, 9, a, 1.5); o.log(1, a); (*p)(3, d); return 0; }
