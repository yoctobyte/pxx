#include <cstdio>
#include <iterator>
#include <type_traits>
template <class T, unsigned long N> unsigned long sz(const T (&)[N]) { return N; }
template <class T, unsigned long N> unsigned long sz2(T (&)[N]) { return N; }
template <class T> const char *kind(const T &) { return std::is_const<T>::value ? "const" : std::is_array<T>::value ? "array" : "plain"; }
template <class T> unsigned long inner(const T &) { return sizeof(T) / sizeof(int); }
int main() {
  int a[2][3] = {};
  const int c[4][5] = {};
  const char *p[4][3] = {};
  const char *Inputs[][3] = {{"-tool", "-actual", "x"}, {"-tool", "-alias=x", "-extra"}};
  std::printf("%lu %lu %lu %lu %zu\n", sz2(a), sz(a), sz(p), sz(c), std::size(Inputs));
  std::printf("%s %s %lu %lu\n", kind(a), kind(c), inner(a), inner(c));
}
