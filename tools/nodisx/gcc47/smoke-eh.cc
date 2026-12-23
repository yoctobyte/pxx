// smoke-eh.cc: C++ exceptions through the g++ 4.7.4 that pxx built and
// pxx --link: a throw across frames, destructors run while unwinding, a
// rethrow, catch by base class, catch (...), and a throw out of a
// constructor. Prints one line; smoke-eh.expected holds host g++'s.
#include <cstdio>
#include <stdexcept>
#include <string>

static int live = 0;
struct Guard {
  const char *n;
  explicit Guard(const char *s) : n(s) { live++; }
  ~Guard() { live--; }
};

static int deep(int k) {
  Guard g("deep");
  if (k == 0) throw std::runtime_error("bottom");
  return deep(k - 1) + 1;
}

struct Bad {
  Guard g;
  Bad() : g("member") { throw 42; }
};

int main() {
  std::string log;
  try { deep(5); } catch (const std::exception &e) { log += e.what(); }
  log += live == 0 ? " unwound" : " LEAK";
  try {
    try { throw std::logic_error("inner"); }
    catch (const std::logic_error &) { log += " caught"; throw; }
  } catch (const std::exception &e) { log += std::string(" re:") + e.what(); }
  try { Bad b; (void)b; } catch (int v) { log += v == 42 ? " ctor" : " ?"; }
  try { throw 3.5; } catch (...) { log += " any"; }
  std::printf("%s live=%d\n", log.c_str(), live);
  return 0;
}
