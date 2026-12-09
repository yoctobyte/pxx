// decltype where libstdc++ puts its detection idioms, each equal to g++:
// - a partial specialization chosen through void_t<decltype(declval<A&>().f(n))>
//   (__is_allocator), and through decltype(void(...)) directly
// - a class template's member alias of decltype naming the class's own,
//   or its base's, static member templates (__result_of_impl's _S_test),
//   in the primary and in a partial specialization
// - a trait builtin over a parameter pack: __is_constructible(T, A...)
#include <stdio.h>

typedef unsigned long size_t;
template<class...> using void_t = void;
template<class T> T&& declval();
struct ft { static constexpr bool value = false; };
struct tt { static constexpr bool value = true; };

template<class T> struct al { typedef T value_type; T* allocate(size_t) { return 0; } };
struct plain { int* allocate(size_t) { return 0; } };
struct none { };
template<class A, class = void> struct is_alloc : ft { };
template<class A> struct is_alloc<A, void_t<typename A::value_type, decltype(declval<A&>().allocate(size_t{}))>> : tt { };
template<class A, class = void> struct can_alloc : ft { };
template<class A> struct can_alloc<A, decltype(void(declval<A&>().allocate(1)))> : tt { };

struct other { template<class F> static double S(int); template<class...> static char S(...); };
template<bool, class F> struct R { };
template<class F> struct R<false, F> : private other { using type = decltype(S<F>(0)); };
template<class F> struct Q : private other { using type = decltype(S<F>(0)); };
template<class F> struct P { static long T(int); using type = decltype(T(0)); };
template<class A> struct W { typedef decltype(declval<A&>().allocate(1)) t; };

template<class T, T v> struct ic { static constexpr T value = v; };
template<class T, class... A> using ctor_ok = ic<bool, __is_constructible(T, A...)>;
template<class T, class... A> struct is_ctor : ctor_ok<T, A...> { };
struct two { two(int, double) { } };

int main() {
  printf("%d %d %d\n", (int)is_alloc<al<char>>::value, (int)is_alloc<plain>::value, (int)is_alloc<none>::value);
  printf("%d %d\n", (int)can_alloc<plain>::value, (int)can_alloc<none>::value);
  R<false, int>::type r = 0; Q<int>::type q = 0; P<int>::type p = 0; W<al<short>>::t w = 0;
  printf("%d %d %d %d\n", (int)sizeof(r), (int)sizeof(q), (int)sizeof(p), (int)sizeof(w));
  printf("%d %d %d %d\n", (int)is_ctor<int, int&&>::value, (int)is_ctor<two, int, double>::value,
         (int)is_ctor<two, int>::value, (int)is_ctor<two, char*, double>::value);
  return 0;
}
