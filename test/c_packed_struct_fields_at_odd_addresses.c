/* Packed structs whose fields sit at odd addresses: elements of an array of
   them, one inside another, elements of an array field, `+=` and `++` there,
   and bit-fields read through a two-byte window. xtensa faults on a word at an
   odd address. bug-a-a-packed-record-at-an-odd-address-faults-on-xtensa */
#include <stdio.h>
#include <string.h>
struct A { char c; int a[3]; short s[2]; float f; double d; long long l; } __attribute__((packed));
struct B { char c; struct A x[2]; char *p; } __attribute__((packed));
#pragma pack(push, 1)
struct P { short s; int i; char t; };
#pragma pack(pop)
#define N __attribute__((noinline))
N int f(struct A *p, int k) { p->a[k] += 7; p->s[k & 1]++; p->f += 1.5f; p->d *= 2; p->l += p->a[k]; return p->a[k] + p->s[1] + (int)p->f + (int)p->d + (int)p->l; }
N struct A cp(struct B *b, int k) { struct A t = b->x[k]; b->x[0] = b->x[1]; t.a[1] = b->x[0].a[2]; b->p = "xyz"; return t; }
N int pk(struct P *p, int n) { int r = 0; for (int i = 0; i < n; i++) { p[i].i -= i; r = r * 5 + p[i].i + p[i].s++; } return r; }
struct Q { int i; char c; } __attribute__((packed));
struct O { char c; struct Q a; } __attribute__((packed));
N int five(struct Q *p, int n) { int t = 0; for (int k = 0; k < n; k++) { p[k].i += k + 1; t = t * 3 + p[k].i + p[k].c; } return t; }
N int nest(struct O *o) { o->a.i *= 2; return o->a.i + o->a.c; }
N int rmw(struct A *p, int k) { p->a[k] += 5; p->a[1]++; --p->s[k]; p->l++; int old = p->a[1]++; return old + p->a[k] + p->s[k]; }
struct W { int m0:23; signed char m1:5; unsigned char m2:5; } __attribute__((packed));
N int win(struct W *p) { p->m2 ^= 5; p->m1 = -3; return p->m0 + p->m1 * 10 + p->m2 + (int)sizeof *p; }
int main(void) {
  struct A a[3]; struct B b; struct P p[3] = {{1, 2, 3}, {4, 70000, 6}, {7, 8, 9}};
  memset(a, 0, sizeof a); memset(&b, 0, sizeof b);
  for (int i = 0; i < 3; i++) { a[i].d = i + 0.5; a[i].f = i; a[i].a[2] = 100 * i; }
  for (int i = 0; i < 3; i++) printf("%d ", f(&a[i], i));
  b.x[0] = a[1]; b.x[1] = a[2]; a[0] = cp(&b, 0);
  printf("%d %d %g %g %s %d %d\n", a[0].a[1], a[0].a[2], a[0].d, b.x[0].f, b.p, pk(p, 3), (int)sizeof b > 60);
  static struct Q q[3] = {{1, 2}, {3, 4}, {5, 6}}; static struct O o = {1, {70000, 3}}; static struct W w[2];
  printf("%d %d %d %d %d\n", five(q, 3), nest(&o), rmw(&a[1], 1), win(&w[0]), win(&w[1]));
  return 0;
}
