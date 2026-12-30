// A braced list's temporary that initializes an object of its own class is
// not copied: the list builds the object in place ([dcl.init]/17.6.1).
// pxx copied it and destroyed the temporary at the end of the full
// expression, so `new D[2] {{4}, {5}}` ran each destructor twice.
#include <cstdio>
struct D { int a = 1; ~D() { std::printf("~D %d\n", a); } };
struct S { int k; D d; };
struct B { int b; };
struct Q : B { D d; };
struct V { int v; V(int x) : v(x) {} ~V() { std::printf("~V %d\n", v); } };
struct W { V v; int w; };
void take(D d) { std::printf("take %d\n", d.a); }
D make() { return D{9}; }
int main() {
  { D a[2] = {{4}, {5}}; std::printf("a\n"); }
  { D x = D{6}; std::printf("x\n"); }
  { S s = {1, {7}}; std::printf("s %d\n", s.d.a); }
  { S *p = new S[1]{{2, {8}}}; std::printf("p\n"); delete[] p; }
  { Q *q = new Q[1]{{{3}, {10}}}; std::printf("q %d\n", q[0].b); delete[] q; }
  { W *w = new W[2]{{V(11), 1}, {V(12), 2}}; std::printf("w\n"); delete[] w; }
  take(D{13});
  { D m = make(); std::printf("m\n"); }
  { D y{14}; D z = y; std::printf("z\n"); }
  return 0;
}
