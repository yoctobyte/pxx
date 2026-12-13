// three gaps on the way to std::mt19937 and std::less<> over pointers
// (LLVM's BalancedPartitioning):
// - GCC's bit builtins fold in constant expressions (std::__lg is
//   __builtin_clzl; random.h's _Select_uint_least_t<std::__lg (__a) ...>)
// - a function template called without template arguments in a template
//   argument of a class template, on a value parameter, is deduced
// - ?: of two pointers has their composite pointer type, so
//   std::common_type_t<N *, const N *> is const N *
#include <cstdio>
#include <functional>
#include <random>
#include <type_traits>
#include <utility>
template <int N> struct V { static const int v = N; };
template <typename U> constexpr U idt (U n) { return n; }
template <typename U> constexpr U lg (U n) { return n < 2 ? 0 : 1 + lg (n / 2); }
template <int s> struct Sel { using type = unsigned long; static const int v = s; };
template <unsigned long a> struct B1 { using T2 = Sel<idt (a)>; };
template <typename T, T a> struct B3 { using T2 = Sel<lg (a) + 1>; };
struct N { int v; };
struct D : N {};
N *p; const N *cq; D *d; void *vp;
#define S(e, T) (int) std::is_same<decltype (e), T>::value
int main () {
  printf ("%d %d %d %d %d %d %d %d\n", V<__builtin_clzl (5UL)>::v, V<__builtin_clz (1u)>::v, V<__builtin_clzll (1ULL)>::v,
          V<__builtin_ctzl (8UL)>::v, V<__builtin_popcount (7u)>::v, V<__builtin_ffs (8)>::v, V<__builtin_parityll (7ULL)>::v,
          V<__builtin_clrsb (-1)>::v);
  printf ("%d %d\n", B1<5>::T2::v, B3<unsigned long, 9>::T2::v);
  printf ("%d %d %d %d %d\n", S (true ? p : cq, const N *), S (true ? cq : p, const N *), S (true ? d : p, N *),
          S (true ? p : vp, void *), (int) std::is_same<std::common_type_t<N *, const N *>, const N *>::value);
  N a[2] {{1}, {2}};
  const N *c1 = &a[1];
  std::mt19937 m (7);
  std::minstd_rand r (7);
  unsigned x = m (), y = r ();
  printf ("%d %d %u %u\n", (int) std::less<> {} (&a[0], c1), (int) std::less<> {} (c1, &a[0]), x, y);
  return 0;
}
