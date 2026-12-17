// operator< (a, b) in call syntax is an unqualified call: ADL on the enum
// finds d::operator<, and the class template instance's hidden friends
// (found by ordinary lookup only as friends) do not compete. nlohmann
// basic_json::less_general has this shape; every json a < b was ambiguous.
#include <cstdio>
#include <type_traits>
namespace d {
enum class V : unsigned char { a, b, c };
inline bool operator<(const V l, const V r) noexcept { return static_cast<int>(l) > static_cast<int>(r); }  // reversed on purpose
}
template <class T> struct J {
  d::V t;
  J(d::V v) : t(v) {}
  friend bool operator<(const J &l, const J &r) noexcept { return less(l, r); }
  template <class S, typename std::enable_if<std::is_scalar<S>::value, int>::type = 0>
  friend bool operator<(const J &l, S r) noexcept { return l < J(r); }
  template <class S, typename std::enable_if<std::is_scalar<S>::value, int>::type = 0>
  friend bool operator<(S l, const J &r) noexcept { return J(l) < r; }
  static bool less(const J &l, const J &r) { return operator<(l.t, r.t); }
};
int main() {
  J<int> x(d::V::a), y(d::V::c);
  std::printf("%d %d\n", (int)(x < y), (int)(y < x));
}
