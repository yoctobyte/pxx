#include <cstdio>
#include <string>
static int live = 0, made = 0, gone = 0;
struct T {
  int v;
  T(int x) : v(x) { ++live; ++made; }
  T(const T &o) : v(o.v) { ++live; ++made; }
  ~T() { --live; ++gone; if (v < 0) std::printf("double destroy\n"); v = -1; }
  bool ok() const { return v > 0; }
};
static T keep(7);
static const T &pick(const T &t) { return t.v > 5 ? keep : t; }
static int val(const T &t) { return t.v; }
struct M { std::string d = "defs-long-enough-to-be-on-the-heap-xxxxx"; const std::string &get(const std::string &) const { return d; } };
int main() {
  M m;
  for (int i = 0; i < 4; ++i) {
    std::string tgt = (i & 1) ? "t" : "";
    const std::string &r = !tgt.empty() ? tgt : m.get("a-key-long-enough-to-be-on-the-heap-xxxx");
    const T &a = (i & 1) ? keep : pick(T(i + 1));
    int b = (i & 2) ? val(T(10 + i)) : val(keep);
    bool c = (i > 1) && T(i).ok();
    bool d = (i > 1) || T(i + 1).ok();
    int e = (i == 0) ? ((i & 1) ? val(T(1)) : val(T(2))) : 3;
    std::printf("%d %s %d %d %d %d %d live %d made %d gone %d\n", i, r.c_str(), (int)(&a == &keep), b, c, d, e, live, made, gone);
  }
  return 0;
}
