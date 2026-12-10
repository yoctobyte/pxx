// noexcept(e) is computed from its operand (it was always false), and a
// constexpr function call in a template argument folds (libstdc++'s
// __call_is_nothrow, behind __is_nothrow_invocable and unordered_map)
#include <stdio.h>
#include <utility>
#include <functional>
#include <vector>
struct H { int operator() (int) const noexcept { return 1; } };
struct G { int operator() (int) const { return 1; } };
struct D { int x; };
int f1 (int) noexcept;
int f2 (int);
struct T { T () {} T (int) noexcept {} ~T () {} };
template <class F> constexpr bool nt () { return noexcept (std::declval<F> () (1)); }
template <bool B> struct bc { static constexpr bool value = B; };
struct tg {};
template <class T> constexpr bool four () { return sizeof (T) == 4; }
template <class T> constexpr bool four_tag (tg) { return sizeof (T) == 4; }
template <class T> struct s2 : bc<four<T> ()> {};
template <class T> struct s3 : bc<four_tag<T> (tg{})> {};
int main () {
  int x = 0;
  printf ("%d %d %d %d\n", (int) noexcept (f1 (1)), (int) noexcept (f2 (1)), (int) noexcept (x + 1), (int) noexcept (new int));
  printf ("%d %d %d %d\n", (int) noexcept (T ()), (int) noexcept (T (1)), (int) noexcept (H () (1)), (int) noexcept (D ()));
  printf ("%d %d\n", (int) nt<const H &> (), (int) nt<const G &> ());
  static_assert (noexcept (f1 (2)), "f1");
  printf ("%d %d %d %d\n", (int) s2<int>::value, (int) s2<char>::value, (int) s3<int>::value, (int) bc<four<int> ()>::value);
  printf ("%d %d\n", (int) std::__is_nothrow_invocable<const std::hash<int> &, const int &>::value,
          (int) std::__is_nothrow_invocable<const G &, int>::value);
  // vector's _M_realloc_append keeps `if constexpr (_S_use_relocate())`'s
  // branch only when sema evaluates it as the emitted call does
  std::vector<int> v;
  for (int k = 0; k < 5; k++) v.push_back (k * k);
  printf ("%zu %d %d\n", v.size (), v[1], v[4]);
  return 0;
}
int f1 (int) noexcept { return 0; }
int f2 (int) { return 0; }
