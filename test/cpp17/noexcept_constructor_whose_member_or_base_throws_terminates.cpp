// An exception from a noexcept constructor's member or base construction
// (implicit or by a mem-initializer) calls std::terminate: the guard
// frame is entered before the constructor's prologue. A constructor that
// cannot throw needs no guard (allocator () noexcept { }).
#include <cstdio>
#include <string>
#include <vector>
#include <sys/wait.h>
#include <unistd.h>
struct Thrower { Thrower() { throw 5; } };
struct HasThrower { Thrower t; int x; HasThrower() noexcept : x(1) {} };
struct InitThrows { int v; static int mk() { throw 6; } InitThrows() noexcept : v(mk()) {} };
struct DefInit { std::string s = std::string(3, 'a'); DefInit() noexcept {} };
struct Plain { int a; char *p; Plain() noexcept : a(3), p(nullptr) {} };
struct Base { Base() { throw 7; } };
struct Der : Base { Der() noexcept {} };
template <class F> static void probe(const char *name, F f) {
  std::fflush(stdout); pid_t p = fork();
  if (p == 0) { try { int r = f(); std::printf("%s returned %d\n", name, r); } catch (...) { std::printf("%s escaped\n", name); } std::fflush(stdout); std::_Exit(0); }
  int st; waitpid(p, &st, 0); if (WIFSIGNALED(st)) std::printf("%s terminated\n", name);
}
int main() {
  Plain pl; std::vector<int> v(3, 4); std::printf("%d %zu\n", pl.a, v.size());
  probe("HasThrower", [] { HasThrower h; return h.x; });
  probe("InitThrows", [] { InitThrows i; return i.v; });
  probe("DefInit", [] { DefInit d; return (int)d.s.size(); });
  probe("Der", [] { Der d; return 1; });
}
