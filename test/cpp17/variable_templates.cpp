#include <stdio.h>
// variable templates: a specialization named with its arguments, its
// initializer instantiated under them (std::is_integral_v<T>). Also an
// explicit specialization's static member (never emitted), and a global
// initialized from a class constant (C read the other global: 0)
template <class T> struct isi { static constexpr bool value = false; };
template <> struct isi<int> { static constexpr bool value = true; };
template <class T> inline constexpr bool isi_v = isi<T>::value;
template <class T> constexpr int sz = sizeof(T);
template <class T> T scaled = T(3) / 2;
template <class T> const char *kind() { return isi_v<T> ? "int" : "other"; }
struct S { static constexpr bool value = true; static const int n = 5; };
int g = S::value + S::n;
int main() {
  scaled<int> += 10;
  printf("%d %d %d %d\n", isi_v<int>, isi_v<double>, sz<int>, sz<char>);
  printf("%d %g %s %s\n", scaled<int>, scaled<double>, kind<int>(), kind<long>());
  printf("%d %d %d\n", isi<int>::value, isi<double>::value, g);
  return 0;
}
