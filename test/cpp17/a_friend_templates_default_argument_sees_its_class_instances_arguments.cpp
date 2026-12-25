// A friend function template defined in a class template takes its
// default template arguments under the instance's arguments: llvm
// TypeSize's `template <typename U = ScalarTy> friend enable_if_t<
// is_signed_v<U>, LeafTy> operator- (const LeafTy &)` is not viable for an
// unsigned quantity, and -Size is the built-in minus on its conversion.
#include <cstdio>
#include <cstdint>
#include <type_traits>
template <typename Leaf, typename V> class Q {
protected:
  V q = 0;
public:
  using ScalarTy = V;
  template <typename U = ScalarTy>
  friend constexpr std::enable_if_t<std::is_signed_v<U>, Leaf> operator-(const Leaf &l) { Leaf c = l; c.q = -c.q; return c; }
};
class TS : public Q<TS, uint64_t> {
public:
  TS(uint64_t v) { q = v; }
  operator ScalarTy() const { return q; }
};
struct AP { long v; bool sle(const AP &r) const { return v <= r.v; } bool sle(uint64_t r) const { return (uint64_t)v <= r; } };
template <typename W> struct R { template <typename U = W> friend int pos(const R &l) { return sizeof(U); } };
int main() { TS t(3); AP a{5}; R<short> r; std::printf("%d %llu %d\n", (int)a.sle(-t), (unsigned long long)-t, pos(r)); }
