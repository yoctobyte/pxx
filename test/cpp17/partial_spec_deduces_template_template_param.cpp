// A partial specialization deducing a template template parameter, and an
// alias template bound to one. Neither ever matched in pxx:
// CxtDedResult gave up on every template template parameter, and Op<A...>
// with Op an alias stayed an unexpanded template-id that never failed.
// The detection idiom (nlohmann/json's is_detected, has_to_json) needs both.
#include <cstdio>
#include <type_traits>
#include <utility>
template<class S, class A> struct cls1 {};
template<class... S> struct clsv {};
template<class V, template<class...> class Op> struct q : std::false_type {};
template<template<class...> class Op> struct q<void, Op> : std::true_type {};
template<class V, template<class, class> class Op> struct q2 : std::false_type {};
template<template<class, class> class Op> struct q2<void, Op> : std::true_type {};

struct nonesuch {};
template<class Default, class AlwaysVoid, template<class...> class Op, class... Args>
struct detector { using value_t = std::false_type; using type = Default; };
template<class Default, template<class...> class Op, class... Args>
struct detector<Default, std::void_t<Op<Args...>>, Op, Args...> { using value_t = std::true_type; using type = Op<Args...>; };
template<template<class...> class Op, class... Args>
using is_detected = typename detector<nonesuch, void, Op, Args...>::value_t;
template<class Default, template<class...> class Op, class... Args>
using detected_or_t = typename detector<Default, void, Op, Args...>::type;

template<class T> struct t0 { static long f (int) { return 0; } };
struct s0 { static void f (int) {} };
template<class S, class... A> using fcall = decltype (S::f (std::declval<A> ()...));
template<class T> using size_type_of = typename T::size_type;
struct has_size { using size_type = short; };

int main () {
  printf ("%d %d %d %d\n", (int) q<void, cls1>::value, (int) q<void, clsv>::value, (int) q2<void, cls1>::value, (int) q<int, cls1>::value);
  printf ("%d %d %d %d\n", (int) is_detected<fcall, s0, int>::value, (int) is_detected<fcall, t0<int>, int>::value,
          (int) is_detected<fcall, s0, int *>::value, (int) is_detected<fcall, t0<int>, int *>::value);
  printf ("%d %d %d\n", (int) std::is_same<detected_or_t<nonesuch, fcall, t0<int>, int>, long>::value,
          (int) std::is_same<detected_or_t<int, size_type_of, has_size>, short>::value,
          (int) std::is_same<detected_or_t<int, size_type_of, s0>, int>::value);
}
