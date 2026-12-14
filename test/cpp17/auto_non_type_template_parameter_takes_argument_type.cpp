// `template <auto A>`: in the instance, A has its argument's type (llvm's
// MathExtras `template <auto Align, typename V, typename T =
// common_uint<decltype (Align), V>> T alignTo (V)`, called as
// alignTo<alignof (NextTy)> (SizeSoFar) in TrailingObjects.h)
#include <cstdint>
#include <cstdio>
#include <type_traits>
template <typename U, typename V> using cu = std::common_type_t<std::make_unsigned_t<U>, std::make_unsigned_t<V>>;
template <typename U, typename V, typename T = cu<U, V>> constexpr T alignTo (U v, V a) { return (v + a - 1) / a * a; }
constexpr uint64_t alignTo (uint64_t v, uint64_t a) { return (v + a - 1) / a * a; }
template <auto A, typename V, typename T = cu<decltype (A), V>> constexpr T alignTo (V v) { return (v + A - 1) / A * A; }
template <auto N> struct K { decltype (N) w = N; int sz () const { return (int) sizeof (N); } };
template <auto N> constexpr auto twice () { return N + N; }
struct S { double d; };
int main () {
  size_t x = 13;
  unsigned u = 5;
  K<'c'> kc;
  K<-7> ki;
  K<10ull> kl;
  printf ("%d %d %d %d %d\n", (int) alignTo<alignof (S)> (x), (int) alignTo<8> (x), (int) alignTo (x, 4),
          (int) std::is_same<decltype (alignTo<8> (x)), unsigned long>::value, (int) std::is_same<decltype (alignTo<8> (u)), unsigned>::value);
  printf ("%c %d %d %d %d %d\n", kc.w, ki.w, kc.sz (), ki.sz (), kl.sz (), (int) twice<-4> ());
  return 0;
}
