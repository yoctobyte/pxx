// A class's member typedef naming a namespace typedef of a decltype (doctest
// declares `typedef decltype(sizeof(void *)) size_t;` in std) is a concrete
// type: the member makes std::iterator_traits' partial specialization match,
// and a template's static member reading iterator_category folds.
#include <cstdio>
#include <iterator>
#include <type_traits>
typedef decltype(sizeof(void *)) usz;
typedef decltype(1 + 1) isz;
struct It {
  using difference_type = usz;
  using value_type = char;
  using pointer = const char *;
  using reference = const char &;
  using iterator_category = std::input_iterator_tag;
};
struct A { using d = usz; };
struct B { typedef isz d; };
struct C {};
template <class T, class = void> struct has_d { static constexpr int v = 0; };
template <class T> struct has_d<T, std::void_t<typename T::d>> { static constexpr int v = 1; };
template <class I> struct adapter {
  static constexpr bool random = std::is_same<typename std::iterator_traits<I>::iterator_category, std::random_access_iterator_tag>::value;
};
int main() {
  std::printf("%d %d %d\n", has_d<A>::v, has_d<B>::v, has_d<C>::v);
  std::printf("%d %d %d\n", (int)std::integral_constant<bool, adapter<It>::random>::value, (int)adapter<const char *>::random,
              (int)std::is_same<std::iterator_traits<It>::difference_type, unsigned long>::value);
  return 0;
}
