// The g++ oracle for cxx_overload.pas: each line is a call site and the
// number of the overload g++ picks. The harness builds the same decls
// and argument expressions and asks CxoResolve.
#include <cstdio>
struct A {}; struct B : A {}; struct C : B {};
struct S { S(int); };              S::S(int) {}
struct T { operator int() const; }; T::operator int() const { return 1; }
struct M { int m(); int m() const; };
int M::m() { return 1; } int M::m() const { return 2; }
enum E { e0 };
int f(int) { return 1; } int f(double) { return 2; }
int h(const char *) { return 1; } int h(bool) { return 2; }
int p(void *) { return 1; } int p(bool) { return 2; }
int k(A *) { return 1; } int k(B *) { return 2; }
int r(int &) { return 1; } int r(const int &) { return 2; }
int r2(int &&) { return 1; } int r2(const int &) { return 2; }
int u(S) { return 1; } int u(...) { return 2; }
int v(int) { return 1; } int v(double) { return 2; }
int n(int *) { return 1; } int n(int) { return 2; }
int e(int) { return 1; } int e(long) { return 2; }
int q(const int *) { return 1; } int q(int *) { return 2; }
int w(int, int = 0) { return 1; } int w(double) { return 2; }
int kb(A &) { return 1; } int kb(B &) { return 2; }
int x(long) { return 1; } int x(int) { return 2; }
int y(float) { return 1; } int y(int) { return 2; }
int z(const A &) { return 1; } int z(A &&) { return 2; }
int main() {
  int i = 0; const M cm{}; M mm; C c; C *pc = &c; int *pi = &i; T t;
  printf("f int %d\n", f(1));
  printf("f float %d\n", f(1.0f));
  printf("f char %d\n", f('a'));
  printf("h strlit %d\n", h("s"));
  printf("p int* %d\n", p(pi));
  printf("k C* %d\n", k(pc));
  printf("r lvalue %d\n", r(i));
  printf("r rvalue %d\n", r(1));
  printf("r2 rvalue %d\n", r2(1));
  printf("r2 lvalue %d\n", r2(i));
  printf("u int %d\n", u(1));
  printf("v T %d\n", v(t));
  printf("n 0 %d\n", n(0));
  printf("n nullptr %d\n", n(nullptr));
  printf("e enum %d\n", e(e0));
  printf("q int* %d\n", q(pi));
  printf("w int %d\n", w(1));
  printf("m nonconst %d\n", mm.m());
  printf("m const %d\n", cm.m());
  printf("kb C %d\n", kb(c));
  printf("x short %d\n", x((short)1) );
  printf("y char %d\n", y('c'));
  printf("z rvalue %d\n", z(A{}));
  printf("z lvalue %d\n", z(c));
}
