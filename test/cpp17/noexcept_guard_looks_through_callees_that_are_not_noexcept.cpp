// A noexcept function's guard may go when what it calls cannot throw,
// noexcept or not (std::min, a plain accessor): the callee's own body
// decides. A throw two calls down, through a recursive function or a
// virtual one, still reaches std::terminate.
#include <algorithm>
#include <cstdio>
#include <sys/wait.h>
#include <unistd.h>
static int leaf(int x) { if (x > 100) throw x; return x; }
static int mid(int x) { return leaf(x) + 1; }
static int plain(int a, int b) { return std::min(a, b) * 2; }
static int rec(int n) { return n <= 0 ? leaf(n + 200) : rec(n - 1); }
struct B { virtual int v(int x) const { return x; } virtual ~B() = default; };
struct D : B { int v(int x) const override { if (x) throw 1; return 0; } };
static int deep(int x) noexcept { return mid(x); }
static int safe(int a, int b) noexcept { return plain(a, b) + std::max(a, b); }
static int viaRec(int n) noexcept { return rec(n); }
static int viaVirt(const B &b, int x) noexcept { return b.v(x); }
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
  std::printf("%d %d\n", safe(3, 9), deep(5));
  probe("deep(500)", [] { return deep(500); });
  probe("viaRec(3)", [] { return viaRec(3); });
  probe("viaVirt", [] { D d; return viaVirt(d, 1); });
  probe("safe", [] { return safe(7, 2); });
}
