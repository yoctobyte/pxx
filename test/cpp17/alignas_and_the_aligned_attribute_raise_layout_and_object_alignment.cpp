// alignas (e), alignas (T) and __attribute__ ((aligned (N))) were skipped
// with the other attributes: every class kept its members' alignment, so
// sizeof (std::aligned_storage<24, 16>::type) was 24 (g++: 32), and llvm's
// TrailingObjectsAligner (`class alignas (Align) ...<Align, ...>`) laid its
// trailing arrays out short. On classes (also a template's, the operand
// folded under the arguments), members, unions, and variables.
#include <cstdio>
#include <cstddef>
#include <cstdint>
#include <type_traits>
struct alignas (8) X {};
struct __attribute__ ((aligned (16))) Y { char c; };
struct Z { alignas (8) char c; };
struct W { char a; char b __attribute__ ((aligned (4))); } __attribute__ ((aligned (32)));
union U { alignas (16) char c; int i; };
template <int A> struct alignas (A) S {};
template <int A, class T> struct P;
template <int A> struct alignas (A) P<A, int> {};
template <class T> struct alignas (T) Q { char c; };
struct D : P<8, int> { char c; };
template <class T> struct M { char a; alignas (sizeof (T)) char b; };
alignas (32) static char gbuf[3];
static int chk (const void *p, int a) { return ((uintptr_t) p % a) == 0; }
__attribute__ ((noinline)) int f (int k) {
  char x = (char) k; Y y; alignas (16) char b[3]; char c[1] __attribute__ ((aligned (16)));
  return chk (&y, 16) + chk (b, 16) * 10 + chk (c, 16) * 100 + x - k;
}
int main () {
  std::printf ("%zu %zu %zu %zu %zu %zu %zu\n", sizeof (X), alignof (Y), sizeof (Z), sizeof (W), offsetof (W, b), sizeof (U), alignof (U));
  std::printf ("%zu %zu %zu %zu %zu %zu %zu %zu\n", sizeof (S<8>), alignof (S<16>), sizeof (P<8, int>), alignof (P<4, int>), sizeof (D), alignof (Q<double>), sizeof (M<long>), offsetof (M<int>, b));
  std::printf ("%zu %zu %zu\n", alignof (std::max_align_t), sizeof (std::aligned_storage<24, 16>::type), alignof (std::aligned_union_t<1, double, long double>));
  int r = 0;
  for (int i = 0; i < 3; i++) { char pad[i + 1]; pad[0] = 0; r += f (i) + pad[0]; }
  std::printf ("%d %d\n", chk (gbuf, 32), r);
}
