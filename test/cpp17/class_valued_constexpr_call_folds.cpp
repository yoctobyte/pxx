#include <cstdio>
#include <cstddef>
struct sv { const char *p; size_t n; constexpr size_t size () const { return n; } constexpr char operator[] (size_t i) const { return p[i]; } };
struct CS { constexpr operator sv () const { return sv {"ab{}", 4}; } };
template <size_t P, typename S> constexpr int tail (S fmt);
template <size_t P, typename S> constexpr int step (S fmt) { constexpr auto str = sv (fmt); return (str[P] == '{') * 10 + tail<P + 1> (fmt); }
template <size_t P, typename S> constexpr int tail (S fmt) {
  if constexpr (P != sv (fmt).size ()) return 1 + step<P> (fmt);
  else return 0;
}
// a constructor, arguments, a base, a nested object, a local
struct view { const char *d; size_t l; constexpr view (const char *s, size_t c) : d (s), l (c) {} constexpr size_t size () const { return l; } constexpr const char *data () const { return d; } };
template <size_t N> constexpr view mk (const char (&s)[N]) { return {s, N - (s[N - 1] == 0 ? 1 : 0)}; }
struct two { view a; int k; constexpr int sum () const { return (int) a.size () + k; } };
constexpr two mk2 (int k) { view v = mk ("hello"); return two {v, k}; }
struct der : view { constexpr der (size_t c) : view ("x", c * 2) {} };
constexpr der mkd (size_t c) { return der (c); }
constexpr int first (view v) { return v.data ()[0]; }
template <int N> struct I { static constexpr int v = N; };
// a cast over a member call as a template argument (was 0)
struct E { constexpr size_t g () const { return 9; } };
// a local constexpr object made through a conversion function
struct VS { constexpr explicit operator view () const { return mk ("ab{}"); } };
template <typename S> int q (S f) { constexpr auto str = view (f); if constexpr (str.data ()[2] == '{') return str.size () == 4; else return 7; }
int main () {
  std::printf ("%d %d\n", I<(int) E ().g ()>::v, q (VS ()));
  std::printf ("%d\n", tail<0> (CS ()));
  if constexpr (mk ("abc").size () == 3) std::puts ("three");
  std::printf ("%d %d %d %d\n", I<mk2 (4).sum ()>::v, I<(int) mk2 (7).a.size ()>::v, I<(int) mkd (6).size ()>::v, I<first (mk ("Zed"))>::v);
  int arr[mk ("four").size ()]; std::printf ("%zu\n", sizeof arr / sizeof *arr);
  constexpr auto t = mk2 (1); std::printf ("%d %d\n", t.k, t.sum ());
}
