// Class template argument deduction from explicit deduction guides
// ([over.match.class.deduct]): llvm's `ArrayRef (p, n)`, and libstdc++'s
// pair, tuple, optional and vector-from-iterators. pxx parsed the guides
// and dropped them, so a class template's bare name was taken as a scalar
// ("a scalar initialised from several values", 7 LLVMSupport units).
// <functional> is included on purpose: it is big enough to rehash the name
// index, and an implicit class instance then hid its template, so
// `std::pair (a, b)` named some pair<...> instance (no viable constructor).
#include <stdio.h>
#include <stddef.h>
#include <functional>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>
template <typename T> class Ref {
 public:
  const T *d = nullptr; size_t n = 0;
  Ref () = default;
  Ref (const T &one) : d (&one), n (1) {}
  constexpr Ref (const T *p, size_t len) : d (p), n (len) {}
  constexpr Ref (const T *b, const T *e) : d (b), n (e - b) {}
  template <typename A> Ref (const std::vector<T, A> &v) : d (v.data ()), n (v.size ()) {}
  size_t size () const { return n; }
  const T &operator[] (size_t i) const { return d[i]; }
};
template <typename T> Ref (const T &) -> Ref<T>;
template <typename T> Ref (const T *, size_t) -> Ref<T>;
template <typename T> Ref (const T *, const T *) -> Ref<T>;
template <typename T> Ref (const std::vector<T> &) -> Ref<T>;
static long sum (Ref<int> r) { long s = 0; for (size_t i = 0; i < r.size (); i++) s += r[i]; return s; }
static double dsum (Ref<double> r) { double s = 0; for (size_t i = 0; i < r.size (); i++) s += r[i]; return s; }
int main () {
  int a[4] = {1, 2, 3, 4};
  double da[2] = {0.5, 0.25};
  std::vector<int> v {5, 6};
  auto r1 = Ref (a, 3);
  Ref r2 (a, a + 4);
  auto r3 = Ref (v);
  Ref r4 = Ref (da, 2);
  printf ("%ld %ld %ld %zu %.2f\n", sum (Ref (a, 2)), sum (r2), sum (r3), r1.size (), dsum (r4));
  std::pair p (1, 2.5);
  auto q = std::pair (std::string ("ab"), 'c');
  std::tuple t (1, 2L, 3.0f);
  std::optional o (42);
  std::vector w (v.begin (), v.end ());
  printf ("%d %.1f %s %c %d %ld %.1f %d %zu %d\n", p.first, p.second, q.first.c_str (), q.second,
          std::get<0> (t), std::get<1> (t), std::get<2> (t), *o, w.size (), w[1]);
}
