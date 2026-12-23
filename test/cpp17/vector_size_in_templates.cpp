// a vector_size that names a template parameter or a constant
#include <cstdio>
#include <type_traits>
template <class T, int N> struct V { typedef T type __attribute__ ((vector_size (N * sizeof (T)))); };
template <class T, int N> using vec = typename V<T, N>::type;
template <class T, unsigned long Bytes> struct simd {
  static constexpr int width = Bytes / sizeof (T);
  using native __attribute__ ((__vector_size__ (Bytes))) = T;
  native v;
  T sum () const { T s = 0; for (int i = 0; i < width; i++) s += v[i]; return s; }
  simd operator+ (const simd &o) const { return { v + o.v }; }
};
constexpr int kBytes = 16;
typedef short v8hi __attribute__ ((vector_size (kBytes)));
typedef int v4si __attribute__ ((vector_size (kBytes / 2 * 2)));

template <class T, int N> T dot (vec<T, N> a, vec<T, N> b)
{
  vec<T, N> p = a * b;
  T s = 0;
  for (int i = 0; i < N; i++) s += p[i];
  return s;
}
template <int N> struct bytes {
  typedef unsigned char U __attribute__ ((vector_size (N)));
  static U fill (int x) { U u; for (int i = 0; i < N; i++) u[i] = x + i; return u; }
};
static const char *name (v4si) { return "v4si"; }
static const char *name (v8hi) { return "v8hi"; }

int main ()
{
  static_assert (std::is_same<vec<int, 4>, v4si>::value, "");
  static_assert (std::is_same<vec<short, 8>, v8hi>::value, "");
  static_assert (sizeof (vec<double, 4>) == 32 && sizeof (simd<char, 8>) == 8, "");
  vec<int, 4> a = { 1, 2, 3, 4 };
  printf ("%d\n", dot<int, 4> (a, a + 1));
  printf ("%g\n", dot<double, 2> (vec<double, 2> { 1.5, 2 }, vec<double, 2> { 4, 0.25 }));
  printf ("%d\n", dot<short, 16> (vec<short, 16> { 1, 2, 3 } + (short) 1, vec<short, 16> { 7, 7, 7 }));
  simd<float, 16> x = { { 1, 2, 3, 4 } }, y = { { 10, 20, 30, 40 } };
  simd<long, 32> z = { { 1, 2, 3, 4 } };
  printf ("%g %ld %d\n", (x + y).sum (), (z + z + z).sum (), simd<long, 32>::width);
  printf ("%d %d\n", bytes<8>::fill (5)[7], bytes<64>::fill (5)[63]);
  printf ("%s %s\n", name (vec<int, 4> {}), name (vec<short, 8> {}));
}
