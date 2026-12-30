#include <cstdio>
#include <cstdlib>
#include <new>
#include <string>
#include <vector>
static int live = 0;
struct T { static int n, lim; int k; T() { if (n == lim) throw 1; k = n++; } T(int x) : T() { k += 10 * x; } T(const T &o) : T() { k += 100; } ~T() { std::printf("~%d ", k); }
  static void *operator new(std::size_t n) { ++live; return std::malloc(n); } static void operator delete(void *p) { if (p) --live; std::free(p); } };
int T::n = 0; int T::lim = 0;
struct B1 { T t; B1() {} ~B1() { std::printf("B1 "); } };
struct B2 { T t; ~B2() { std::printf("B2 "); } };
struct H : B1, B2 { T a, b; int z = 3; T c[2]; H() {} H(int) : b(4) { if (T::lim == 98) throw 2; } H(char) : H() { throw 3; } H(long q) : H() { if (q == 1) return; throw 4; } ~H() { std::printf("H "); } };
struct I : B1, B2 { T a, b; T c[2]; };
struct A { T a, b, c; };
struct V { T v; ~V() { std::printf("V "); } };
struct W1 : virtual V { T w; W1() {} ~W1() { std::printf("W1 "); } };
struct W2 : virtual V { T w; };
struct D : W1, W2 { T d; D() { if (T::lim == 98) throw 5; } virtual ~D() { std::printf("D "); } };
struct F : B1 { T a, b; F() try : b(2) { if (T::lim == 98) throw 6; } catch (int e) { std::printf("[ftry %d] ", e); } };
struct R { T a; int m; R(int x) : m(x) { if (x == 1) return; throw 7; } ~R() { if (m == 1) return; std::printf("R "); } };
struct Tm { T a; std::string s; Tm() : s(std::string("abc") + "def") { if (T::lim == 98) throw 8; std::string l = s; if (T::lim == 97) return; throw 9; } };
struct Nx { T a; Nx() noexcept(false) { throw 11; } };
template <class X> struct Q { X x; X y; Q(const X &p) : x(p), y(p) { if (T::lim == 98) throw 12; } };
template <class Fn> static void run(const char *s, int lim, Fn f) { T::n = 0; T::lim = lim; try { f(); std::printf("no throw "); } catch (int e) { std::printf("caught %d ", e); } std::printf("%s %d live %d\n", s, lim, live); }
int main() {
  for (int l = 0; l < 8; l++) { run("H", l, [] { H h; }); run("H1", l, [] { H h(1); }); run("I", l, [] { I i; }); run("A", l, [] { A a; });
    run("D", l, [] { D d; }); run("F", l, [] { F f; }); run("newH", l, [] { delete new H; }); run("newT", l, [] { delete new T(1); });
    run("Hc", l, [] { A a; A b(a); }); run("Q", l, [] { T t; Q<T> q(t); }); run("vec", l, [] { std::vector<A> v(2); }); }
  run("H", 98, [] { H h(1); }); run("Hchar", 98, [] { H h('a'); }); run("Hlong1", 98, [] { H h(1L); }); run("Hlong2", 98, [] { H h(2L); });
  run("D", 98, [] { D d; }); run("F", 98, [] { F f; }); run("R1", 98, [] { R r(1); }); run("R2", 98, [] { R r(2); });
  run("Tm", 98, [] { Tm t; }); run("Tm", 97, [] { Tm t; }); run("Tm", 96, [] { Tm t; }); run("Nx", 98, [] { Nx u; });
  run("Q", 98, [] { T t; Q<T> q(t); }); run("in", 98, [] { try { H h(1); } catch (int) { std::printf("in "); } T x; H h; });
  std::puts("end");
}
