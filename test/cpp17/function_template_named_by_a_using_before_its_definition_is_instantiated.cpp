// A function template declared, named by a using-declaration, then
// defined: an instance made through the using is instantiated from the
// definition (llvm Hashing.h: get_hashable_data's `using
// llvm::hash_value;` before hash_value (const std::pair<T, U> &) is
// defined; HashingTest had an undefined reference).
#include <cstdio>
#include <cstddef>
#include <utility>
#include <type_traits>
namespace ll {
typedef std::size_t hc;
template <typename T> std::enable_if_t<std::is_integral<T>::value, hc> hash_value(T v) { return (hc)v * 31 + 7; }
template <typename T, typename U> hc hash_value(const std::pair<T, U> &arg);
namespace detail {
template <typename T> struct is_hashable : std::integral_constant<bool, std::is_integral<T>::value> {};
template <typename T> std::enable_if_t<is_hashable<T>::value, T> get_hashable_data(const T &v) { return v; }
template <typename T> std::enable_if_t<!is_hashable<T>::value, hc> get_hashable_data(const T &v) { using ll::hash_value; return hash_value(v); }
}
template <typename... Ts> hc hash_combine(const Ts &...args) { hc h = 0; ((h = h * 1000003 + (hc)detail::get_hashable_data(args)), ...); return h; }
template <typename T, typename U> hc hash_value(const std::pair<T, U> &arg) { return hash_combine(arg.first, arg.second); }
}
int main() {
  std::printf("%zu %zu\n", ll::hash_value(std::make_pair('0', std::make_pair(1ull, '2'))), ll::hash_combine('0', ll::hash_combine(1ull, '2')));
}
