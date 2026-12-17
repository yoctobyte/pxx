// static_cast of a class to a scalar, or a builtin operator's class operand,
// deduces a conversion function template from the wanted type. Only plain
// conversion functions were looked at, so `template <class T, enable_if_t<
// is_arithmetic<T>::value, int> = 0> explicit operator T () const` gave "no
// conversion ... for a builtin operator" (nlohmann's custom number type
// class_int, static_cast<number_unsigned_t> (number_integer), in the
// unit-custom-number-types test).
#include <cstdio>
#include <cstdint>
#include <type_traits>
namespace cn {
class ci {
 public:
  ci () = default;
  ci (int v) : value (v) {}
  template <typename T, typename std::enable_if<std::is_arithmetic<T>::value, int>::type = 0>
  explicit operator T () const { return static_cast<T> (value * 2); }
  friend bool operator< (ci l, ci r) { return l.value < r.value; }
 private:
  std::int64_t value;
};
struct cj { long v; operator long () const { return v; } template <class T> explicit operator T () const { return T (99); } };
}
template <class I, class U> int cmp (const I &i, U u) { return (i < 0) ? 7 : (static_cast<U> (i) < u); }
int main () {
  const cn::ci a (5), b (-3);
  const cn::cj c {4};
  std::printf ("%d %d %lu %d %d\n", cmp (a, 11ul), cmp (b, 1ul), static_cast<unsigned long> (a),
               (int) static_cast<double> (a), (int) static_cast<long> (c));
}
