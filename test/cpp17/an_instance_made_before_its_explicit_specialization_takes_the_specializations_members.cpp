#include <cstdio>
#include <type_traits>
template <class T, class E = void> struct Info {};
template <class K, class I = Info<K>, bool C = false> struct It {
  const K *p = nullptr;
  It() = default;
  explicit It(const K *q) : p(q) {}
  template <bool CS, class = typename std::enable_if<!CS && C>::type> It(const It<K, I, CS> &o) : p(o.p) {}
  int key() const { return I::hash(*p); }
};
template <class K, class I = Info<K>> struct Map {
  K k[1];
  using iterator = It<K, I>;
  using const_iterator = It<K, I, true>;
  iterator begin() { return iterator(k); }
  const_iterator begin() const { return const_iterator(k); }
};
struct Range { long a, b; };
struct Iface {
  using Bins = Map<Range>;
  using const_bin_iterator = Bins::const_iterator;
  virtual const_bin_iterator begin() const = 0;
  virtual ~Iface() {}
};
template <> struct Info<Range> { static int hash(const Range &r) { return (int)(r.a * 10 + r.b); } };
struct State : Iface {
  Iface::Bins Bins;
  const_bin_iterator begin() const override { return Bins.begin(); }
};
int main() {
  State s; s.Bins.k[0] = Range{4, 2};
  const Iface &f = s;
  std::printf("%d\n", f.begin().key());
}
