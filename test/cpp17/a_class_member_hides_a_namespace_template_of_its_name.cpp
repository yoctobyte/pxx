// [basic.lookup.unqual]: inside a class template, an unqualified name finds
// the class's member before a namespace-scope declaration. fmt's
// float_traits has `static constexpr int num_bits` and fmt::detail has a
// function template num_bits<T>(); pxx bound `num_bits <= 32` in
// float_traits's `std::conditional<...>` to the function template, the
// argument never folded, and every fmt program stopped ("the value of
// argument 1 of template `conditional` is not a constant").
#include <cstdio>
#include <cstdint>
#include <type_traits>

template <typename T> constexpr int num_bits () { return sizeof (T) * 8; }
template <typename T> constexpr int width () { return 1; }

template <typename F> struct tr {
  static constexpr bool small = std::is_same<F, float>::value;
  static constexpr int num_bits = small ? 32 : 64;
  enum { width = small ? 2 : 3 };
  using sig = typename std::conditional<num_bits <= 32, uint32_t, uint64_t>::type;
  using w = typename std::conditional<32 >= num_bits && width == 2, char, short>::type;
};

template <typename F> int h (F) {
  using c = typename tr<F>::sig;
  char x[num_bits<c> () / 4];
  return sizeof x;
}

int main () {
  std::printf ("%d %d %zu %zu %zu %zu\n", h (1.0f), h (2.0), sizeof (tr<float>::sig), sizeof (tr<double>::sig),
               sizeof (tr<float>::w), sizeof (tr<double>::w));
  std::printf ("%d %d\n", num_bits<uint16_t> (), width<int> ());
  return 0;
}
