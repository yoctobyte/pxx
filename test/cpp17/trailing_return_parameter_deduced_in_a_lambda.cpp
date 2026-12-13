// a function template's trailing return type naming its own parameter
// (decltype(__cont.begin()), decltype(_M_t._M_count_tr(__x))) is deduced
// for a call in a lambda body too: the parameter is not an outer local the
// lambda would have to capture (cmake's std::map::count and std::begin
// called in lambdas)
#include <cstdio>
#include <iterator>
#include <map>
#include <string>
#include <vector>
struct T { template <class X> int ctr(const X&) const { return 1; } };
template <class K> struct M {
  T t;
  int count(const K&) const { return 2; }
  template <class X> auto count(const X& x) const -> decltype(t.ctr(x)) { return t.ctr(x); }
};
template <class C> auto beg(C& c) -> decltype(c.size()) { return c.size(); }
struct V { int size() { return 7; } };
struct F { int a; };
int main() {
  M<int> m; V v; F f; std::map<F*, int> fm; fm[&f] = 3; std::vector<int> iv{4, 5};
  int outer = 10;
  auto l1 = [&m]() { return m.count(4) + m.count(4L) * 10; };
  auto l2 = [&v, outer]() { return beg(v) + outer; };
  auto l3 = [&](F* p) { return (int)fm.count(p) + *std::begin(iv) + (int)std::size(iv); };
  auto l4 = [&](int k) { auto in = [&]() { return beg(v) + k + outer; }; return in(); };
  std::printf("%d %d %d %d\n", l1(), l2(), l3(&f), l4(1));
  return 0;
}
