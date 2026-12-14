// A header's namespace-scope `auto` reference, named unqualified in a class
// template member's trailing decltype that a void_t probe and a detection
// idiom try. The variable is deduced on use, not when it is declared.
#include <cstdio>
#include <type_traits>
#include <type_traits>
#include <utility>
template <typename T> struct holder { static inline constexpr T value {}; };
struct box { int v = 0; };
template <typename B> void put (B &b, int x) { b.v = 2 * x; }
struct put_fn {
  template <typename B, typename V> auto operator() (B &b, V &&v) const -> decltype (put (b, std::forward<V> (v)), void ()) {
    put (b, std::forward<V> (v));
  }
};
inline constexpr const auto &put_cpo = holder<put_fn>::value;
template <typename V> struct serializer {
  template <typename B, typename T> static auto to (B &b, T &&v) -> decltype (put_cpo (b, std::forward<T> (v)), void ()) {
    put_cpo (b, std::forward<T> (v));
  }
};
template <typename S, typename B, typename T, typename = void> struct has_to : std::false_type {};
template <typename S, typename B, typename T>
struct has_to<S, B, T, std::void_t<decltype (S::to (std::declval<B &> (), std::declval<T> ()))>> : std::true_type {};
template <typename T, std::enable_if_t<has_to<serializer<T>, box, T>::value, int> = 0>
box make (T &&v) { box b; serializer<T>::to (b, std::forward<T> (v)); return b; }
struct nonesuch {};
template <class Default, class AlwaysVoid, template <class...> class Op, class... Args> struct detector { using value_t = std::false_type; };
template <class Default, template <class...> class Op, class... Args> struct detector<Default, std::void_t<Op<Args...>>, Op, Args...> { using value_t = std::true_type; };
template <template <class...> class Op, class... Args> using is_detected = typename detector<nonesuch, void, Op, Args...>::value_t;
template <typename S, typename... Args> using to_function = decltype (S::to (std::declval<Args> ()...));
