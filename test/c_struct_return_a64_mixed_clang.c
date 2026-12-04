/* clang's half of c_struct_return_a64_mixed (see the _pxx file): AAPCS64
   record results across a clang/pxx object boundary, both directions.
   bug-c-aarch64-returns-a-small-struct-through-x8-where-aapcs64-uses-x0-x1 */
struct P { long a, b; };
struct W { __int128 v; };
struct S3 { int a, b, c; };
struct D2 { double x, y; };
struct F3 { float a, b, c; };
struct B5 { char c[5]; };
struct L3 { long a, b, c; };          /* 24 bytes: via x8 on both sides */
struct P c_p(long x) { struct P r = { x, x * 3 }; return r; }
struct W c_w(long x) { struct W r; r.v = ((__int128)x << 64) | 7; return r; }
struct S3 c_s3(int x) { struct S3 r = { x, x + 1, x + 2 }; return r; }
struct D2 c_d2(double x) { struct D2 r = { x, x * 2 }; return r; }
struct F3 c_f3(float x) { struct F3 r = { x, x * 2, x * 3 }; return r; }
struct B5 c_b5(int x) { struct B5 r = {{ x, x + 1, x + 2, x + 3, x + 4 }}; return r; }
struct L3 c_l3(long x) { struct L3 r = { x, x + 1, x + 2 }; return r; }
extern struct P px_p(long x);
extern struct W px_w(long x);
extern struct S3 px_s3(int x);
extern struct D2 px_d2(double x);
extern struct F3 px_f3(float x);
extern struct B5 px_b5(int x);
extern struct L3 px_l3(long x);
long clang_side(void) {
  struct P p = px_p(5); struct W w = px_w(9); struct S3 s = px_s3(20);
  struct D2 d = px_d2(1.5); struct F3 f = px_f3(2.0f); struct B5 b = px_b5(60);
  struct L3 l = px_l3(70);
  return p.a * 100000000L + p.b * 1000000L + (long)(w.v >> 64) * 10000 + (long)w.v * 1000
       + s.a + s.b + s.c + (long)(d.x * 10) + (long)(d.y * 100) + (long)(f.a + f.b + f.c)
       + b.c[0] + b.c[4] + l.a + l.c;
}
