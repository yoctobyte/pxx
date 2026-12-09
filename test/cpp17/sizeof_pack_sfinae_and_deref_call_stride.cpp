// sizeof...(P) in a deduced signature's SFINAE condition folds under the
// deduced pack (tuple's deleted __get_helper, i >= sizeof...(_Types), and
// its constructors' constraints). And the C backend scales pointer
// arithmetic on *f() for f returning T** (libstdc++ vector's end() - begin()
// is *base() - *base(): it was a byte count).
#include <stdio.h>
#include <tuple>
#include <vector>

template <bool B, class T = void> struct en {};
template <class T> struct en<true, T> { typedef T type; };
template <bool B, class T = void> using en_t = typename en<B, T>::type;
template <class... E> struct Tup {};
template <unsigned long I, class... E> int f(const Tup<E...> &) { return 1; }
template <unsigned long I, class... E> en_t<(I >= sizeof...(E)), int> f(Tup<E...> &) { return 2; }

static int *g[2];
static int **at(int i) { return &g[i]; }
struct It { int *p; int *const &base() const { return p; } };
long dist(const It &a, const It &b) { return a.base() - b.base(); }

int main() {
  Tup<int, long> t;
  printf("%d %d\n", f<0>(t), f<5>(t));
  std::tuple<int, long> tl(3, 4L);
  std::tuple<int> t1(9);
  std::get<1>(tl) += 10;
  printf("%d %ld %d\n", std::get<0>(tl), std::get<1>(tl), std::get<0>(t1));
  int a[8];
  g[0] = a; g[1] = a + 3;
  int *x = *at(1) + 1;
  It i0{a}, i5{a + 5};
  printf("%ld %ld %ld %ld\n", (long)(*at(1) - *at(0)), (long)(*at(1) - g[0]), (long)(x - a), dist(i5, i0));
  std::vector<int> v;
  for (int k = 0; k < 5; k++) v.push_back(k * k);
  int s = 0;
  for (int e : v) s += e;
  printf("%zu %d\n", v.size(), s);
  return 0;
}
