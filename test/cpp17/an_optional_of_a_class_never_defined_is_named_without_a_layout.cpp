#include <cstdio>
#include <optional>
class Desc;
struct Src {
  virtual ~Src() {}
  std::optional<Desc> (*hook)(unsigned) = nullptr;
  virtual int count() const { return 1; }
};
struct Ext : Src { int n; Ext(int k) : n(k) {} int count() const override { return n; } };
int main() { Ext e(4); Src &s = e; std::printf("%d %d\n", s.count(), s.hook == nullptr); }
