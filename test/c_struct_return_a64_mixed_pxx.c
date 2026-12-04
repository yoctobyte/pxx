/* pxx's half of c_struct_return_a64_mixed: a pxx aarch64 object linked by
   pascal26 --link against a clang object (_clang.c). AAPCS64 returns a record
   of 16 bytes or less in x0/x1, an HFA of float/double in s0..s3/d0..d3, and a
   larger one through x8. pxx used x8 for all of them, so a clang callee's
   small struct crashed the pxx caller and a clang caller of a pxx function
   read garbage. Both directions, plus a call through a function pointer and
   a 5-byte struct beside a guard byte (the store must be exact).
   bug-c-aarch64-returns-a-small-struct-through-x8-where-aapcs64-uses-x0-x1 */
#include <stdio.h>
struct P { long a, b; };
struct W { __int128 v; };
struct S3 { int a, b, c; };
struct D2 { double x, y; };
struct F3 { float a, b, c; };
struct B5 { char c[5]; };
struct L3 { long a, b, c; };
struct P px_p(long x) { struct P r = { x, x * 3 }; return r; }
struct W px_w(long x) { struct W r; r.v = ((__int128)x << 64) | 7; return r; }
struct S3 px_s3(int x) { struct S3 r = { x, x + 1, x + 2 }; return r; }
struct D2 px_d2(double x) { struct D2 r = { x, x * 2 }; return r; }
struct F3 px_f3(float x) { struct F3 r = { x, x * 2, x * 3 }; return r; }
struct B5 px_b5(int x) { struct B5 r = {{ x, x + 1, x + 2, x + 3, x + 4 }}; return r; }
struct L3 px_l3(long x) { struct L3 r = { x, x + 1, x + 2 }; return r; }
extern struct P c_p(long x);
extern struct W c_w(long x);
extern struct S3 c_s3(int x);
extern struct D2 c_d2(double x);
extern struct F3 c_f3(float x);
extern struct B5 c_b5(int x);
extern struct L3 c_l3(long x);
extern long clang_side(void);
struct G { struct B5 b; char guard; };
int main(void) {
  struct P p = c_p(5); struct W w = c_w(9); struct S3 s = c_s3(20);
  struct D2 d = c_d2(1.5); struct F3 f = c_f3(2.0f); struct L3 l = c_l3(70);
  struct G g; g.guard = 'Z'; g.b = c_b5(60);
  struct D2 (*fp)(double) = c_d2; struct D2 e = fp(4.0);
  struct P (*fq)(long) = c_p; struct P q = fq(11);
  printf("%ld %ld | %ld %ld | %d %d %d\n", p.a, p.b, (long)(w.v >> 64), (long)w.v, s.a, s.b, s.c);
  printf("%.1f %.1f | %.1f %.1f %.1f | %ld %ld %ld\n", d.x, d.y, f.a, f.b, f.c, l.a, l.b, l.c);
  printf("%c%c%c%c%c %c | %.1f %.1f | %ld %ld\n", g.b.c[0], g.b.c[1], g.b.c[2], g.b.c[3], g.b.c[4],
         g.guard, e.x, e.y, q.a, q.b);
  printf("clang side: %ld\n", clang_side());
  return 0;
}
