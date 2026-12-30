/* C11 6.3.1.2 for a _Bool bit-field: any value stored that is not 0 is 1.
   Output as gcc. bug-c-a-store-to-a-bool-bitfield-keeps-the-low-bit */
#include <stdio.h>
struct S { unsigned x : 3; _Bool e : 1, f : 1; _Bool g; int n : 4; };
struct S mk(void) { struct S s = { 1, 1, 0, 1, 3 }; return s; }
static void more(void);
int main(void) { more(); struct S s = { 0 }, *p = &s; int k = 6; double d = 0.5;
 s.e = 2; printf("%d ", s.e); s.e += 1; printf("%d ", s.e); s.e = k; printf("%d ", s.e); s.e++; printf("%d ", s.e); s.e--; printf("%d ", s.e); s.e--; printf("%d ", s.e); s.e |= 4; printf("%d ", s.e); s.e *= 2; printf("%d ", s.e); s.e ^= 3; printf("%d ", s.e); s.e -= 5; printf("%d ", s.e); s.e = d; printf("%d ", s.e); s.e = 0; s.e += d; printf("%d ", s.e); s.e <<= 1; printf("%d ", s.e); s.e = p; printf("%d\n", s.e);
 p->f = 8; p->f += 7; printf("%d ", p->f); printf("%d ", (p->f = 4)); printf("%d ", (p->f += 3)); printf("%d ", p->f++); printf("%d ", ++p->f); printf("%d ", p->f--); printf("%d ", --p->f); printf("%d\n", p->x);
 struct S t = { 7, 4, k, 2, 1 }; printf("%d %d %d %d ", t.e, t.f, t.g, t.n); struct S u = { .f = 256, .e = d }; printf("%d %d ", u.e, u.f); t.g += 3; t.g++; printf("%d ", t.g); t.n += 9; printf("%d %d\n", t.n, mk().e); return 0; }
#include <stdint.h>
struct W { uint64_t a : 40; _Bool b : 1; unsigned c : 5; _Bool d : 1; } __attribute__((packed));
struct Q { _Bool on : 1, off : 1; }; static struct Q gq = { 4, 0 }, ga[2] = { { .off = 8 }, { 1, 1 } };
static int f(int x) { return x; } static _Bool fb(struct Q *q) { return q->on; }
static void more(void) { struct W w = { 1, 9, 31, 0 }; w.d = 0x100; w.b = !w.b; w.c -= w.d; struct Q *q = &ga[0]; float fl = 0.25f; long long big = 1ll << 40; int *np = 0;
 printf("%d %d %d %d | ", w.b, w.c, w.d, (int)sizeof w); q->on = big; printf("%d ", q->on); q->on = fl; q->off = np; printf("%d %d ", q->on, q->off); q->off = q->on & 2; printf("%d ", q->off); q->off = ga[1].on + ga[1].off; printf("%d ", q->off);
 printf("%d %d %d ", gq.on, ga[0].off, q->on - 2 < 0); printf("%d %d %d %d ", ~q->on, -q->on, !q->on, q->on << 3); printf("%d %d ", f(q->on), fb(q)); printf("%d %d %d ", _Generic(q->on + 0, int: 1, default: 2), q->on ? 5 : 6, q->on == 1); q->on = q->off = 2; printf("%d%d ", q->on, q->off); int i = 3; (i > 2 ? q : &gq)->on = i & 4; printf("%d ", q->on); q->on ^= 1; q->on &= 2; printf("%d ", q->on); double z = q->off * 1.5 + q->off; printf("%g %d\n", z, q->off + q->off); }
