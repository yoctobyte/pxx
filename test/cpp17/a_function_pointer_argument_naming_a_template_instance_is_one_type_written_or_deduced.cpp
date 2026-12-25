// A template argument that is a function pointer type whose parameter
// names a class template instance: written in a declared return type it
// kept the template-id, deduced from &fs it had the instance, and the two
// were different types (llvm StructurizeCFG.cpp, make_filter_range over
// filter_iterator<W, bool (*)(const NodeRef &)>: no viable iterator_range).
#include <cstdio>
#include <type_traits>
#include <utility>
template <typename I> struct range { I b, e; range(I x, I y) : b(x), e(y) {} };
template <typename It, typename P> struct filt { It i; P p; filt(It a, P q) : i(a), p(q) {} };
template <typename It, typename P> range<filt<It, P>> mk(It a, It b, P p) { return range<filt<It, P>>(filt<It, P>(a, p), filt<It, P>(b, p)); }
template <class A> struct Q { A a; };
struct SGT {
  using NodeRef = std::pair<const int *, bool *>;
  static bool fs(const NodeRef &N) { return *N.second; }
  static bool gs(const Q<int> &N) { return N.a > 1; }
  using CIT = filt<const int *, bool (*)(const NodeRef &)>;
  static range<CIT> ch(const NodeRef &N) { return mk(N.first, N.first + 2, &fs); }
  static range<filt<int, bool (*)(const Q<int> &)>> cq() { return mk(1, 2, &gs); }
};
int main() {
  int a[3] = {1, 2, 3}; bool t = true;
  auto r = SGT::ch({a, &t});
  auto q = SGT::cq();
  std::printf("%d %d %d %d\n", *r.e.i, (int)r.b.p({a, &t}), q.e.i, (int)q.b.p(Q<int>{3}));
}
