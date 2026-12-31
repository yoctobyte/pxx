/* c_objects_struct_values_a.c calls, _b.c defines; tools/c_objects_cross.sh links them */
#include "c_objects_struct_values.h"
static int four(double d) { d += d; d += d; return (int)d; }
int main(void)
{
  struct N n = {{{1, 2, 3}}, 77, {55}}; struct C3 (*volatile pc3)(struct C3, int) = rc3;
  struct S1 s1 = {7}; struct S3 s3 = {1, 2, 3}; struct I2 i2 = {5, 6}; struct I3 i3 = {7, 8, 9}; struct I4 i4 = {10, 11, 12, 13}; struct LL ll = {(3ll << 32) + 4};
  struct D2 d2 = {1.5, 2.5}; struct FI fi = {0.25f, 9}; struct B b, (*volatile pb)(struct B, struct C3) = rb; struct P p = {3, 1000}; union U u; struct LL l5 = {5};
  _Complex float c = 1.5f + 2.5fi; _Complex double z = 3.5 + 4.5i; _Complex float (*volatile pcf)(int, _Complex float, int) = cf;
  struct I4 (*volatile pi4)(struct I4, struct I4) = ri4; int (*volatile pv)(int, struct I3, ...) = va; int i;
  for (i = 0; i < 30; i++) b.a[i] = i;
  n.x = rc3(n.x, 4); printf("rc3 %d %d %d %d %d\n", n.x.c[0], n.x.c[1], n.x.c[2], n.g, n.s.a);
  n.x = pc3(n.x, 1); printf("pc3 %d %d %d %d %d\n", n.x.c[0], n.x.c[1], n.x.c[2], n.g, n.s.a);
  s3 = rs3(s3, s1); printf("rs3 %d %d %d\n", s3.a, s3.b, s3.c);
  i2 = ri2(i2, ll); printf("ri2 %d %d\n", i2.a, i2.b);
  i3 = ri3(2, i3); printf("ri3 %d %d %d\n", i3.a, i3.b, i3.c);
  i4 = ri4(i4, i4); printf("ri4 %d %d %d %d\n", i4.a, i4.b, i4.c, i4.d);
  i4 = pi4(i4, ri4(i4, i4)); printf("pi4 %d %d %d %d\n", i4.a, i4.b, i4.c, i4.d);
  d2 = rd2(3, d2, fi); printf("rd2 %d %d\n", four(d2.a), four(d2.b));
  b = pb(rb(b, n.x), n.x); printf("rb %d %d %d\n", b.a[0], b.a[28], b.a[29]);
  p = rp(p, 2); printf("rp %d %d\n", p.t, p.v);
  u.d = 1.25; u = ru(2, u); printf("ru %d\n", four(u.d));
  l5 = rll(1, l5, i3, l5, 2); printf("rll %d\n", (int)l5.v);
  printf("many %d\n", many(1, i2, 2, i3, l5, 3, n.x, b, s1, 4.0, i4));
  c = cf(2, c, 1); printf("cf %d %d\n", four(__real__ c), four(__imag__ c));
  c = pcf(2, c, 1); printf("pcf %d %d\n", four(__real__ c), four(__imag__ c));
  z = cd(2, 3, 4, z, 5); printf("cd %d %d\n", four(__real__ z), four(__imag__ z));
  printf("va %d %d\n", va(2, i3, n.x, l5, 5, d2, i3, n.x, l5, 6, d2, i3), pv(1, i3, n.x, l5, 5, d2, i3));
  i3 = vr(l5, 3, i2, i2, i2); printf("vr %d %d %d\n", i3.a, i3.b, i3.c);
  n.x = v3(2, n.x, n.x); printf("v3 %d %d %d %d %d\n", n.x.c[0], n.x.c[1], n.x.c[2], n.g, n.s.a);
  return 0;
}
