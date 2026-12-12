// std::common_type of three or more types, and the partial ordering behind
// it. libstdc++ folds common_type<A, B, R...> through
//   __common_type_fold<C, __common_type_pack<R...>, __void_t<typename C::type>>
// against
//   __common_type_fold<C, R, void>.
// The first is more specialized (its second argument is a Pack), but only if
// `__void_t<typename C::type>` over a synthesized C counts as void. pxx kept
// the alias unexpanded because its argument was dependent, so the two were
// ambiguous: common_type<int, long, long>::type was not declared, and
// common_type_t<char, short, long> came out int (chrono's duration_cast
// between periods failed with "a dependent name outside a template
// instantiation", ninja's metrics.cc).
#include <stdio.h>
#include <type_traits>
#include <chrono>

template <typename...> using void_t = void;
template <typename T> struct Has { typedef T type; };
template <typename...> struct Pack {};
template <typename, typename, typename = void> struct Fold;
template <typename C, typename... R> struct Fold<C, Pack<R...>, void_t<typename C::type> > { static int w () { return 1; } };
template <typename C, typename R> struct Fold<C, R, void> { static int w () { return 2; } };

template <typename A, typename B> int in_template ()
{
  using cr = typename std::common_type<A, B, long>::type;
  return (int) sizeof (cr) * 10 + (int) sizeof (std::common_type_t<A, char, B, short>);
}

int main ()
{
  printf ("%d %d %d %d\n", Fold<Has<int>, Pack<long> >::w (), Fold<int, Pack<long> >::w (),
          (int) sizeof (std::common_type<int, long, long>::type), (int) sizeof (std::common_type_t<char, short, long>));
  printf ("%d %d %ld %ld\n", in_template<int, long> (), in_template<char, short> (),
          (long) std::chrono::duration_cast<std::chrono::milliseconds> (std::chrono::seconds (2)).count (),
          (long) std::chrono::duration_cast<std::chrono::seconds> (std::chrono::milliseconds (4500)).count ());
  return 0;
}
