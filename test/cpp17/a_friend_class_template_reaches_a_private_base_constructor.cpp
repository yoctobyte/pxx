#include <cstdio>
#include <vector>
class Impl {
private:
  template <unsigned N> friend class Set;
  Impl() = default;
  Impl(const Impl &) = default;
  Impl &operator=(const Impl &) = default;
  Impl(Impl &&) = default;
  Impl &operator=(Impl &&) = default;
public:
  int n = 0;
  void add() { ++n; }
};
template <unsigned N> class Set : public Impl { int buf[N]; };
int main() {
  std::vector<Set<8>> v;
  v.push_back(Set<8>());
  v.back().add(); v.back().add();
  Set<4> s; s.add();
  std::printf("%d %d\n", v.back().n, s.n);
}
