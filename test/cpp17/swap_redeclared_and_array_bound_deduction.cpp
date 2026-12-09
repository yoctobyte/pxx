// libstdc++'s swap: declared in <type_traits> with an alias-template
// return type, defined in <bits/move.h> with the alias spelled out: one
// function template, not two overloads. The array overload deduces its
// bound N from T (&)[N]. Reduced by pxx2 from the gcc census (25 files).
#include <stdio.h>
#include <stddef.h>
#include <utility>
template <bool B, typename T = void> struct en {};
template <typename T> struct en<true, T> { typedef T type; };
template <bool B, typename T = void> using en_t = typename en<B, T>::type;
template <typename... C> struct all { static const bool value = true; };
template <typename... C> using Require = en_t<all<C...>::value>;
template <typename T> struct movable { static const bool value = true; };
namespace s {
  template <typename T> inline Require<movable<T> > swap(T &, T &);
  template <typename T> inline typename en<all<movable<T> >::value>::type swap(T &a, T &b) { T t = a; a = b; b = t; }
  template <typename T, size_t N> en_t<movable<T>::value> swap(T (&a)[N], T (&b)[N]);
  template <typename T, size_t N> typename en<movable<T>::value>::type swap(T (&a)[N], T (&b)[N]) {
    for (size_t i = 0; i < N; i++) swap(a[i], b[i]);
  }
}
template <class T, size_t N> size_t count(T (&)[N]) { return N; }
int main() {
  int i = 3, j = 4;
  s::swap(i, j);
  int a[3] = {1, 2, 3}, b[3] = {7, 8, 9};
  s::swap(a, b);
  long c[2] = {5, 6}, d[2] = {0, 1};
  std::swap(c, d);
  std::swap(i, j);
  printf("%d %d %d %d %ld %ld %zu\n", i, j, a[0], b[2], c[1], d[0], count(a));
  return 0;
}
