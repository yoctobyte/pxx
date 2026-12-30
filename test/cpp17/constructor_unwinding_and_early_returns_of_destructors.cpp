#include <cstdio>
#include <string>
#include <memory>
#include <map>
#include <functional>
static int lim = 99, n = 0;
struct T { int k; T() { if (n == lim) throw 1; k = n++; } ~T() { std::printf("~%d ", k); } };
struct V { T v; };
struct D : virtual V { T a, b; D() try { if (lim == 98) throw 2; if (lim == 97) return; } catch (...) { std::printf("[D] "); } };
struct E : D { T e; E() : D() { if (lim == 96) throw 3; } virtual ~E() { if (lim == 95) return; std::printf("E "); } };
struct L { T a; std::function<int()> f; L() : f([this] { if (lim) return a.k; return 0; }) { auto g = [] { return; }; g(); if (lim == 94) throw 4; } ~L() { auto g = [] { return; }; g(); for (int i = 0; i < 3; i++) { std::string s("loop"); if (i == 1) return; } } };
struct Vd : virtual V { T x; Vd() {} Vd(int) : Vd() { throw 5; } ~Vd() { if (lim) return; } };
template <class X, int N> struct Arr { X x[N]; std::string s = std::string(50, 'q'); Arr() { if (lim == 93) throw 6; } ~Arr() { switch (N) { case 2: return; default: std::printf("def "); } } };
struct O { struct In { T t; ~In() { if (lim) return; } } in; std::unique_ptr<T> p; O() : p(new T) { if (lim == 92) throw 7; } };
struct Ne { T t; std::string s; Ne() noexcept : s("a string long enough to allocate") {} ~Ne() { return; } };
struct An { union { int i; float f; }; T t; struct { int q, r; }; std::string s; An() : i(3), t(), q(1), s("x") { if (lim == 91) throw 8; } };
struct Self { T t; Self *next = nullptr; Self(int d) { if (d) { Self s(d - 1); if (d == 2) return; } else if (lim == 90) throw 9; } };
void g(bool dtor) { struct Loc { T t; bool d; ~Loc() { if (d) return; std::printf("loc "); } } l{ T(), dtor }; if (lim == 89) throw 10; }
template <class F> void run(const char *s, int l, F f) { n = 0; lim = l; try { f(); std::printf("ok "); } catch (int e) { std::printf("c%d ", e); } std::printf("%s %d\n", s, l); }
int main() {
  for (int l : { 0, 1, 2, 3, 4, 89, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99 }) {
    run("D", l, [] { D d; }); run("E", l, [] { E e; }); run("L", l, [] { L e; }); run("Vd", l, [] { Vd e; }); run("Vd1", l, [] { Vd e(1); });
    run("Arr2", l, [] { Arr<T, 2> e; }); run("Arr3", l, [] { Arr<T, 3> e; }); run("O", l, [] { O e; }); run("An", l, [] { An e; }); run("Self", l, [] { Self e(3); }); run("g", l, [] { g(true); g(false); });
    run("sh", l, [] { auto p = std::make_shared<E>(); std::unique_ptr<E> q(new E); });
    run("map", l, [] { std::map<std::string, Arr<T,2>> m; m["a"]; m["b"]; }); }
  run("Ne", 99, [] { Ne x; });
}
