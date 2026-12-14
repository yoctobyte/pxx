// A header's namespace-scope `auto` reference to a class template's static
// member, named first inside a decltype that a SFINAE check evaluates
// (nlohmann's to_json customization point object).
#include <type_traits>
#include <utility>
namespace nl {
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
  template <typename B, typename T> static auto to (B &b, T &&v) -> decltype (::nl::put_cpo (b, std::forward<T> (v)), void ()) {
    ::nl::put_cpo (b, std::forward<T> (v));
  }
};
template <typename S, typename B, typename T, typename = void> struct has_to : std::false_type {};
template <typename S, typename B, typename T>
struct has_to<S, B, T, std::void_t<decltype (S::to (std::declval<B &> (), std::declval<T> ()))>> : std::true_type {};
template <typename T, std::enable_if_t<has_to<serializer<T>, box, T>::value, int> = 0>
box make (T &&v) { box b; serializer<T>::to (b, std::forward<T> (v)); return b; }
}
