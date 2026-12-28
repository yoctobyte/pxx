#include <cstdio>
#include <initializer_list>
#include <utility>
#include <vector>
struct CD { int kind; std::vector<const char *> names; unsigned args; CD(int k, std::initializer_list<const char *> n, unsigned a) : kind(k), names(n), args(a) {} };
template <typename T> class CDM {
  std::vector<std::pair<CD, T>> v;
public:
  CDM(std::initializer_list<std::pair<CD, T>> &&l) : v(l) {}
  const T *lookup(unsigned i) const { return i < v.size() ? &v[i].second : nullptr; }
  unsigned size() const { return v.size(); }
};
struct M {
  int r = 0;
  void hErase(int a) const { const_cast<M *>(this)->r += a; }
  void hErase(int a, int b) const { const_cast<M *>(this)->r += a * b; }
  void hClear() const { const_cast<M *>(this)->r += 1000; }
  using One = void (M::*)(int) const;
  using Two = void (M::*)(int, int) const;
  using Zero = void (M::*)() const;
  CDM<Zero> z = { {{1, {"clear"}, 0}, &M::hClear} };
  CDM<One> o = { {{1, {"erase"}, 1}, &M::hErase}, {{1, {"erase_after"}, 1}, &M::hErase} };
  CDM<Two> t = { {{1, {"erase"}, 2}, &M::hErase} };
};
int main() {
  M m; (m.*(*m.o.lookup(0)))(3); (m.*(*m.t.lookup(0)))(4, 5); (m.*(*m.z.lookup(0)))();
  std::printf("%d %u %u %u\n", m.r, m.z.size(), m.o.size(), m.t.size());
}
