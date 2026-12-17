// Overloads taking the same explicit template arguments differ by their
// parameters: a constant expression calls the one its argument converts to,
// not the newest declared (nlohmann's input_adapter_supports_seek<A> over
// std::true_type and std::false_type, called with is_detected<...>{}).
#include <cstdio>
#include <type_traits>
template <class...> using void_t = void;
template <class Default, class AlwaysVoid, template <class...> class Op, class... Args> struct detector { using value_t = std::false_type; };
template <class Default, template <class...> class Op, class... Args> struct detector<Default, void_t<Op<Args...>>, Op, Args...> { using value_t = std::true_type; };
struct nonesuch {};
template <template <class...> class Op, class... Args> using is_detected = typename detector<nonesuch, void, Op, Args...>::value_t;
template <class A> using detect_seek = decltype(A::supports_seek);
template <class A> constexpr bool supports_seek(std::true_type) { return A::supports_seek; }
template <class A> constexpr bool supports_seek(std::false_type) { return false; }
struct seekable { static constexpr bool supports_seek = true; };
struct plain {};
template <class A> struct lexer {
  static constexpr bool seek = supports_seek<A>(is_detected<detect_seek, A>{});
  int pick(std::true_type) const { return 1; }
  int pick(std::false_type) const { return 0; }
  int which() const { return pick(std::integral_constant<bool, seek>{}); }
  int folded() const { return std::integral_constant<bool, seek>::value; }
};
int main() {
  std::printf("%d %d %d %d\n", lexer<seekable>().which(), lexer<plain>().which(), lexer<seekable>().folded(), (int)lexer<seekable>::seek);
  return 0;
}
