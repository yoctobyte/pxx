// A noexcept function whose body cannot throw needs no guard frame (the
// pxx runtime's pxx_cxx_noexcept_enter); one whose body may throw keeps
// it, and an exception leaving it calls std::terminate. Each probe runs
// in a child process; std::terminate aborts it, which the parent sees.
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
struct S { int a = 3; int get() const noexcept { return a; } int twice() const noexcept { return get() * 2; } };
static int may(int x) { if (x > 5) throw x; return x; }
static int callsMay(int x) noexcept { return may(x) + 1; }
static int may2(int x) { return may(x); }
static int throwsItself(int x) noexcept { if (x > 0) return may2(x + 9); return 0; }
struct T { std::string s; };
static std::size_t copies(const T &t) noexcept { T c = t; return c.s.size(); }
static int viaPtr(int (*fp)(int), int x) noexcept { return fp(x); }
static int pure(int a, int b) noexcept { int r = 0; for (int i = 0; i < a; ++i) r += b; return r; }
template <class F> static void probe(const char *name, F f) {
  std::fflush(stdout);
  pid_t p = fork();
  if (p == 0) {
    try { int r = f(); std::printf("%s returned %d\n", name, r); }
    catch (...) { std::printf("%s escaped\n", name); }
    std::fflush(stdout);
    std::_Exit(0);
  }
  int st; waitpid(p, &st, 0);
  if (WIFSIGNALED(st)) std::printf("%s terminated\n", name);
}
int main() {
  S s; std::string str("hello");
  std::printf("%d %d %d %zu\n", s.get(), s.twice(), pure(4, 5), str.size());
  probe("callsMay(1)", [] { return callsMay(1); });
  probe("callsMay(9)", [] { return callsMay(9); });
  probe("throwsItself", [] { return throwsItself(1); });
  probe("copies", [] { T t{"abc"}; return (int)copies(t); });
  probe("viaPtr", [] { return viaPtr(may, 7); });
}
