/* structs by value past the reach of a load's offset, 1- to 3-byte ones beside
   live neighbours, and a function pointer declared behind a struct variable */
#include <stdio.h>
#include <stdarg.h>
struct B { int a[1500]; }; struct C3 { unsigned char c[3]; }; struct D { double d; }; struct S { short a, b; }; struct U2 { char c[2]; };
struct B mk(int k) { struct B b; for (int i = 0; i < 1500; i++) b.a[i] = i * k; return b; }
int sum(int x, struct B b, int y, struct D d) { long s = 0; for (int i = 0; i < 1500; i++) s += b.a[i]; return s + x + y + (int)d.d; }
struct C3 c3(struct C3 a, int k) { a.c[0] += k; a.c[2] -= k; return a; }
struct S s2(struct S a, struct U2 b) { a.a += b.c[0]; a.b += b.c[1]; return a; }
int va(int n, struct B b, ...) { va_list ap; va_start(ap, b); struct B q = va_arg(ap, struct B); int z = va_arg(ap, int); va_end(ap); return b.a[1499] + q.a[1499] + z + n; }
int main(void) {
  struct B b = mk(3); struct D d = {7.5}; int (*volatile f)(int, struct B, int, struct D) = sum; struct B e, (*volatile m)(int) = mk;
  printf("%d %d\n", sum(1, b, 2, d), f(1, m(2), 2, d));
  struct { struct C3 x; char g; } h = {{{1, 2, 30}}, 'G'}; h.x = c3(h.x, 5); struct C3 (*volatile g)(struct C3, int) = c3; h.x = g(h.x, 1);
  printf("%d %d %d %c\n", h.x.c[0], h.x.c[1], h.x.c[2], h.g);
  struct S s = s2((struct S){10, 20}, (struct U2){{1, 2}}); e = m(4); printf("%d %d %d %d\n", s.a, s.b, va(5, mk(1), mk(2), 9), e.a[1499]);
  return 0; }
