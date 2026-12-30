#include "c_objects_struct_abi.h"
int main(void)
{
  struct C1 a = {1}; struct I1 b = {2}; struct I2 c = {3, 4}; struct I3 d = {5, 6, 7}; struct D1 e = {1.5}; struct DI f = {2.5, 3};
  union FF u; union F1F2 v; union DS w; union FI x; struct UF y;
  struct I6 q;
  printf("args %d %d %d %d %d %d\n", c1(a, 2), i1(1, b, 2), i2(1, c, 2), i3(1, d, 2), d1(1, e, 2), di(1, f, 2));
  printf("ret %d %d %d %d\n", rc1(9).a, ri1(9).a, ri2(9).b, ri3(9).c);
  q = ri6(1, 2, 3);
  printf("ret6 %d %d %d %d %d %d\n", q.a[0], q.a[1], q.a[2], q.a[3], q.a[4], q.a[5]);
  printf("retf %g %g %g\n", rd1(9).d, (double)rf2(9).a, (double)rf2(9).b);
  printf("mix %d\n", mix(1, c, 2, d, 3ll << 32, b, 2.5, c));
  u.a = 1; v.b[0] = 9; v.b[1] = 3; w.a = 4; x.a = 6; y.u.a = 7; y.c = 8;
  printf("unions %d\n", u1(u, 2, v, w, 5, x, y, 0));
  printf("retu %g %g %g %g %g\n", (double)ruf(1).b, (double)rf12(2).b[1], rds(3).b.d, (double)rfi(4).a, (double)ruv(5).c);
  printf("ptr %d\n", pri3(4).b);
  return 0;
}
