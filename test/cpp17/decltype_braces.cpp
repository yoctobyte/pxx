#include <stdio.h>
#include <string.h>
// decltype types (the emitter printed them as int: decltype((a)) r = a was a
// copy, not a reference), a decltype base, brace elision into a member
// array (std::array), nested braced lists, and __func__
struct A { int e[4]; };
struct B { int k; int e[2]; };
struct P { int x, y; };
struct Q { P p; int z; };
int gm[2][2] = {1, 2, 3, 4};
int g3[3][2][2];
struct M { int e[3][2]; };
struct N { const char *s; char b[4]; };
N gn = {"ab", "cd"};
P parr[2] = {1, 2, 3, 4};
struct base { static constexpr int value = 7; int m = 3; };
base make_base();
struct D : decltype(make_base()) {};
int g(int) { return 1; }
long gl(long x) { return x; }
static const char *where() { return __func__; }
int main() {
  int a = 4;
  decltype(a) b = 5;
  decltype(g(0)) c = 6;
  decltype((a)) r = a;
  r = 9;
  decltype(gl(0)) big = 1L << 40;
  printf("%d %d %d %zu %d\n", b, c, a, sizeof(decltype(gl(0))), (int)(big >> 40));
  A x = {1, 2, 3, 4};
  B y = {7, 8, 9};
  A z{5, 6};
  Q q = {{1, 2}, 3};
  Q q2 = {4, 5, 6};
  printf("%d %d %d %d %d %d\n", x.e[3], y.e[1], z.e[1] + z.e[3], q.p.y + q.z, q2.p.x + q2.z, x.e[0]);
  D d;
  printf("%d %d %s %s\n", D::value, d.m, where(), strcmp(__FUNCTION__, "main") == 0 ? "main" : "?");
  // multi-dimensional arrays (a subscript of a decayed row read garbage),
  // a char array member from a string literal (cast to the array type)
  int l[2][2] = {{5, 6}, {7, 8}};
  M mm = {{{1, 2}, {3, 4}, {5, 6}}};
  N ln = {"x", "yz"};
  g3[2][1][1] = 42;
  int *row = gm[1];
  int (*rp)[2] = l;
  printf("%d %d %d %d %d %d %d\n", gm[1][0], row[1], l[1][1], g3[2][1][1], mm.e[2][1], rp[1][0], *(gm[1] + 1));
  printf("%s %s %s %d %d\n", gn.b, ln.s, ln.b, parr[1].x, parr[0].y);
  return 0;
}
