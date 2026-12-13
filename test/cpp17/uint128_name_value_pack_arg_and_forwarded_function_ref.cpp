// leveldb's env_posix.cc and googletest 1.15:
//  - gcc's predeclared __uint128_t / __int128_t start a declaration
//    (gtest-printers.h: void PrintTo(__uint128_t v, ...));
//  - a pack expanded through a value template argument:
//    std::get<_Ind>(std::move(_M_t))... in std::thread's _Invoker;
//  - a function lvalue through a forwarding reference: std::forward
//    lowers to `*(F*)&(*__t)`, and `&*fp` took the address of fp itself,
//    so std::thread (w, 7) and std::__invoke (w, 9) jumped to the stack.
#include <thread>
#include <tuple>
#include <functional>
#include <utility>
#include <stdio.h>
static int g;
static void w (int x) { g += x; }
static unsigned long hi (__uint128_t v) { return (unsigned long) (v >> 64); }
static long lo (__int128_t v) { return (long) v; }
template <size_t...> struct IT {};
template <class Tu> struct Inv {
  Tu t;
  template <size_t... I> int call (IT<I...>) { return sum (std::get<I> (std::move (t))...); }
  static int sum (int a, int b, int c) { return a * 100 + b * 10 + c; }
};
template <class F> void call2 (F &&f) { std::forward<F> (f) (4); }
int main () {
  __uint128_t u = ((__uint128_t) 3 << 64) | 5;
  Inv<std::tuple<int, int, int>> v {std::make_tuple (1, 2, 3)};
  call2 (w);
  std::__invoke (w, 10);
  std::invoke (w, 100);
  std::tuple<void (*) (int), int> tp (w, 1000);
  std::get<0> (tp) (std::get<1> (tp));
  std::thread th (w, 10000);
  th.join ();
  printf ("%lu %ld %d %d\n", hi (u), lo ((__int128_t) -7), v.call (IT<0, 1, 2> ()), g);
}
