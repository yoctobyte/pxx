// A function parameter whose template parameters all sit in non-deduced
// contexts (`int (*)(const typename std::iterator_traits<It>::value_type *,
// ...)`) deduces nothing ([temp.deduct.call]/1). Its argument, a
// captureless lambda, converts to the function pointer once It is
// deduced from the others. pxx deduced from it and failed: llvm
// OptimizedStructLayout.cpp:106's array_pod_sort (FirstFlexible, E, [](...) -> int).
#include <stdio.h>
#include <stdlib.h>
#include <iterator>
struct Field { int a; };
template <class It>
void pod_sort (It s, It e, int (*cmp) (const typename std::iterator_traits<It>::value_type *,
                                       const typename std::iterator_traits<It>::value_type *)) {
  qsort (&*s, e - s, sizeof (*s), reinterpret_cast<int (*) (const void *, const void *)> (cmp));
}
template <class T> struct Box { using type = T; };
template <class T> T add (T a, typename Box<T>::type b) { return a + b; }
static int desc (const int *l, const int *r) { return *r - *l; }
int main () {
  Field f[3] = {{3}, {1}, {2}};
  Field *b = f, *e = f + 3;
  pod_sort (b, e, [] (const Field *l, const Field *r) -> int { return l->a - r->a; });
  int v[4] = {5, 9, 1, 7};
  pod_sort (v, v + 4, desc);
  printf ("%d %d %d | %d %d %d %d | %ld\n", f[0].a, f[1].a, f[2].a, v[0], v[1], v[2], v[3], add (3L, 4));
}
