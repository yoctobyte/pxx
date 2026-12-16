// `Builder<H, en::little>::HasAddHashT` named as a template template
// argument in a function template's SFINAE return type. pxx took a
// specialization with any non-literal value argument for dependent inside
// a template, so `B<H, en::little>::` was a dependent qualifier, the member
// alias template parsed as an expression, is_detected's Op became a value,
// and the probe never failed: g (42) chose the constrained overload. An
// enumerator of an enumeration outside any class template's pattern is a
// constant like a literal. llvm HashBuilder.h's HasAddHashT
// (HashingTest's hash_value(42) ambiguous; reduced by frank).
#include <cstdio>
#include <type_traits>
#include <utility>
namespace en_sfinae {
namespace d {
template <class, template <class...> class Op, class... A> struct det { using value_t = std::false_type; };
template <template <class...> class Op, class... A> struct det<std::void_t<Op<A...>>, Op, A...> { using value_t = std::true_type; };
}
template <template <class...> class Op, class... A> using is_detected = typename d::det<void, Op, A...>::value_t;
enum en { little, big, native = little };
enum class sc { a, b };
template <class H, en E> struct Builder {
  template <class T> using HasAddHashT = decltype (addHash (std::declval<Builder &> (), std::declval<T &> ()));
};
template <class H, sc S> struct Scoped { template <class T> using X = typename T::nope; template <class T> using Y = T *; };
struct Hasher {};
namespace hd { using HB = Builder<Hasher, en::little>; using HS = Scoped<Hasher, sc::b>; }
template <class T> std::enable_if_t<is_detected<hd::HB::HasAddHashT, T>::value, int> g (const T &) { return 1; }
int g (...) { return 0; }
template <class T> std::enable_if_t<is_detected<Builder<Hasher, big>::HasAddHashT, T>::value, int> h (const T &) { return 1; }
int h (...) { return 0; }
template <class T> std::enable_if_t<is_detected<hd::HS::X, T>::value, int> k (const T &) { return 1; }
int k (...) { return 0; }
template <class T> std::enable_if_t<is_detected<hd::HS::Y, T>::value, int> m (const T &) { return 1; }
int m (...) { return 0; }
int run () { std::printf ("%d %d %d %d\n", g (42), h (42), k (42), m (42)); return 0; }
}
int main () { return en_sfinae::run (); }
