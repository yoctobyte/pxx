// A throw inside a full-expression destroys the temporaries already made in
// it, last made first ([except.ctor]/2): `f (R (1), R (-1))` destroys the
// R (1) when the R (-1) throws. pxx destroyed temporaries only at the end of
// the full-expression, so a throw skipped them: nlohmann json's allocator
// test (std::map::emplace (S (...), S (...)) under a failing allocator).
// Also temporaries made in one arm of ?:, lambdas with captures, an
// initializer_list's elements, and the normal path in a loop. Which
// argument is made first is unspecified (g++ goes right to left), so only
// the count of live objects is printed. And a named return value, built in
// the caller's slot: a throw before its return destroys it (json's parse ()
// leaked the half-built value of every failed parse).
#include <cstdio>
#include <initializer_list>
#include <string>

static int live = 0;
struct R {
  int v;
  R(int x) : v(x) { if (x < 0) throw x; live++; }
  R(const R &o) : v(o.v) { live++; }
  ~R() { live--; }
};
static void take2(R, R) {}
static void ref2(const R &, const R &) {}
template <class... T> static void fwd(T &&...) {}
static int val(const R &a) { return a.v; }
static R named(int x) { R r(1); if (x < 0) throw x; return r; }
static int sum(std::initializer_list<R> l) { int s = 0; for (auto &r : l) s += r.v; return s; }

int main(int argc, char **) {
  try { take2(R(1), R(-1)); } catch (int e) { std::printf("caught %d live %d\n", e, live); }
  try { ref2(R(2), R(-2)); } catch (int e) { std::printf("caught %d live %d\n", e, live); }
  try { fwd(R(3), R(4), R(-3)); } catch (int e) { std::printf("caught %d live %d\n", e, live); }
  try { int k = val(R(5)) + val(R(-5)); (void)k; } catch (int e) { std::printf("caught %d live %d\n", e, live); }
  try { int k = argc > 0 ? val(R(6)) + val(R(-6)) : 0; (void)k; } catch (int e) { std::printf("caught %d live %d\n", e, live); }
  try { int k = argc > 5 ? val(R(7)) : val(R(-7)); (void)k; } catch (int e) { std::printf("caught %d live %d\n", e, live); }
  try { R c(8); auto f = [c](int x) { return c.v + val(R(x)); }; int k = f(-8); (void)k; } catch (int e) { std::printf("caught %d live %d\n", e, live); }
  try { int k = sum({R(9), R(10), R(-9)}); (void)k; } catch (int e) { std::printf("caught %d live %d\n", e, live); }
  try { R n = named(-11); (void)n; } catch (int e) { std::printf("caught %d live %d\n", e, live); }
  { R n = named(11); std::printf("named %d live %d\n", n.v, live); }
  int total = 0;
  for (int i = 0; i < 3; i++) total += val(R(i + 20)) + sum({R(1), R(2)});
  std::printf("loop total %d live %d\n", total, live);
  try { throw 99; } catch (int e) { std::printf("after %d live %d\n", e, live); }
  return 0;
}
