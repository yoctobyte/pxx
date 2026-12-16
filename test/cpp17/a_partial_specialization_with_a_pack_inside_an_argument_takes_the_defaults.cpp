// A partial specialization written without the primary's defaulted
// parameter, its pack used only inside an argument
// (`Info<std::variant<Ts...>>` of `Info<T, Enable = void>`), matches as
// one without a pack does: on the written arguments, the rest the
// defaults. pxx left every specialization with a pack parameter to match
// the whole list, one argument against two, so the primary was taken and
// h was not declared. llvm DenseMapInfoVariant.h's
// DenseMapInfo<std::variant<Ts...>>::getHashValue (reported by frank).
#include <cstdio>
#include <utility>
#include <variant>
namespace pd {
template <typename... T> struct V {};
template <typename T, typename Enable = void> struct Info { static unsigned h () { return 0; } };
template <typename... Ts> struct Info<V<Ts...>> { static unsigned h () { return 10 + sizeof... (Ts); } };
template <typename... Ts> struct Info<std::variant<Ts...>> {
  static unsigned h (const std::variant<Ts...> &v) { return 20 + (unsigned) v.index (); }
};
template <typename A, typename B> struct Info<std::pair<A, B>> { static unsigned h () { return 30; } };
// a pack at the top level still stands for the trailing arguments
template <typename T, typename... R> struct M { static int h () { return -1; } };
template <typename T, typename... R> struct M<T *, R...> { static int h () { return (int) sizeof... (R); } };
int run () {
  std::variant<int, int, double> k (std::in_place_index<1>, 1);
  std::printf ("%u %u %u %u %u\n", Info<V<int, char>>::h (), Info<V<>>::h (), Info<std::variant<int, int, double>>::h (k),
               Info<std::pair<int, char>>::h (), Info<int>::h ());
  std::printf ("%d %d %d\n", M<int *, char, long>::h (), M<int *>::h (), M<int, char>::h ());
  return 0;
}
}
int main () { return pd::run (); }
