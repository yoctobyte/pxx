#include <cstdio>
struct T { int v; T(int x) : v(x) { printf("T%d ", v); } ~T() { printf("~T%d ", v); } };
struct M { int v; M(int x) : v(x) { printf("M%d ", v); } ~M() { printf("~M%d ", v); } };
union U { T a; M b; int c; U() : a(5) { throw 1; } U(int) : b(6) { throw 2; } U(char) : c(1) { throw 3; } U(long) : a(7) {} U(short) : a(8) { try { throw 4; } catch (int) { printf("in "); } throw 5; } ~U() {} };
struct S { T x; union { T a; M b; }; M y; S() : x(1), a(2), y(3) { throw 1; } S(int) : x(4), y(5) { throw 2; } S(long) : x(1), b(2), y((throw 9, 3)) {} ~S() { a.~T(); } };
template <class X> union V { X a; char d; V(int i) : a(i) { if (i > 3) throw i; } ~V() { a.~X(); } };
struct D { T q; U u; D() : q(9), u(7) { throw 1; } };
#define TRY(...) try { __VA_ARGS__; printf("done "); } catch (int e) { printf("caught %d", e); } puts("");
int main() {
  TRY(U u) TRY(U u(1)) TRY(U u('c')) TRY(U u(1L)) TRY(U u((short)1)) TRY(U *p = new U()) TRY(S s) TRY(S s(1)) TRY(S s(1L)) TRY(V<T> v(2)) TRY(V<T> v(4)) TRY(D d)
}
