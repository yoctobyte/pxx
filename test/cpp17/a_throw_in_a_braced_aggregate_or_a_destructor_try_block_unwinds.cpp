// A braced aggregate whose later element throws destroys the members (and
// bases) already built ([dcl.init.aggr], [except.ctor]/3): `A a = { T (1),
// T (-2) };` left the T (1), and so did `new A { ... }`. A destructor's
// function try block destroys the members before its handler runs and
// rethrows at the handler's end ([except.handle]/13, /15): pxx swallowed
// the exception there and destroyed nothing.
#include <cstdio>
static int live = 0;
struct T { int v; T(int x) : v(x) { if (x < 0) throw x; live++; } T(const T &o) : v(o.v) { live++; } ~T() { live--; } };
struct A { T a, b; };
struct A3 { T a; int k; T b; T c; };
struct B { T base; };
struct DB : B { T m; };
struct Arr { T t[2]; T u; };
struct D { T m{3}; ~D() noexcept(false) try { throw 7; } catch (...) { std::printf("dtor handler live %d\n", live); } };
int main() {
  try { A a = { T(1), T(-2) }; (void)a; } catch (int e) { std::printf("agg %d live %d\n", e, live); }
  try { A3 a = { T(1), 2, T(3), T(-4) }; (void)a; } catch (int e) { std::printf("agg3 %d live %d\n", e, live); }
  try { A *p = new A{ T(1), T(-2) }; (void)p; } catch (int e) { std::printf("new agg %d live %d\n", e, live); }
  try { DB d = { { T(1) }, T(-5) }; (void)d; } catch (int e) { std::printf("base %d live %d\n", e, live); }
  try { Arr a = { { T(1), T(2) }, T(-6) }; (void)a; } catch (int e) { std::printf("array member %d live %d\n", e, live); }
  { A ok = { T(1), T(2) }; std::printf("built %d %d live %d\n", ok.a.v, ok.b.v, live); }
  try { D d; } catch (int e) { std::printf("dtor rethrown %d live %d\n", e, live); }
  std::printf("end live %d\n", live);
}
