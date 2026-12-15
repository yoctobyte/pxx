#include <cstdio>
#include <memory>
#include <string>
struct Counted {
  static int copies, moves;
  int v;
  Counted(int x) : v(x) {}
  Counted(const Counted &o) : v(o.v) { ++copies; }
  Counted(Counted &&o) : v(o.v) { ++moves; o.v = -1; }
};
int Counted::copies = 0, Counted::moves = 0;
struct Base {
  std::unique_ptr<std::string> reason;
  std::shared_ptr<int> map;
  Counted c;
  Base(std::shared_ptr<int> m, std::unique_ptr<std::string> r, Counted cc)
    : reason(std::move(r)), map(std::move(m)), c(std::move(cc)) {}
  virtual ~Base() {}
};
struct Derived : Base {
  using Base::Base;
};
int main() {
  auto m = std::make_shared<int>(7);
  Derived d(m, std::make_unique<std::string>("why"), Counted(3));
  std::printf("%s %d %ld %d copies=%d\n", d.reason->c_str(), *d.map, m.use_count(), d.c.v, Counted::copies);
  return 0;
}
