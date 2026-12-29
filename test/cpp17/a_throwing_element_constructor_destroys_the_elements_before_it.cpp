#include <cstdio>
#include <cstdlib>
#include <new>
static int live = 0;
void *operator new[](std::size_t n) { ++live; return std::malloc(n); }
void operator delete[](void *p) noexcept { if (p) --live; std::free(p); }
void operator delete[](void *p, std::size_t) noexcept { if (p) --live; std::free(p); }
struct T { static int n, lim; int k; T() { if (n == lim) throw 1; k = n++; } T(int x) : T() { k += 10 * x; } ~T() { std::printf("~%d ", k); } };
int T::n = 0; int T::lim = 3;
struct P { static int n; int k; P() { if (n == 2) throw 2; k = n++; } }; int P::n = 0;
struct M { T a[4]; M() {} };
template <class F> static void run(const char *s, F f) { T::n = P::n = 0; try { f(); std::printf("no throw "); } catch (int e) { std::printf("caught %d ", e); } std::printf("%s live %d\n", s, live); }
int main() {
  run("local", [] { T a[4]; });
  run("local 2d", [] { T x; T a[2][2]; });
  run("listed", [] { T a[5] = { 1, 2, 3, 4 }; });
  run("listed then default", [] { T a[5] = { 1, 2 }; });
  run("new[]", [] { delete[] new T[4]; });
  run("new[]{}", [] { delete[] new T[4]{}; });
  run("new[] no destructor", [] { delete[] new P[4]; });
  run("nested", [] { T a[2]; try { T b[3]; } catch (int) { std::printf("in "); } });
  run("member", [] { M m; });
  T::lim = 99; run("enough", [] { T a[2] = { 5, 6 }; T b[2]; delete[] new T[2]; });
  static T once[2]; std::puts("end");
}
