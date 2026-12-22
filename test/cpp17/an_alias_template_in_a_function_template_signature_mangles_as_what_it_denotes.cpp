// An alias template in a function template's signature mangles as what it
// denotes: std::enable_if_t<C, int> as NSt9enable_ifI...E4typeE, ptr_t<T>
// as PT_ (g++). pxx mangled the alias names.
#include <cstdio>
#include <type_traits>
template <typename T> std::enable_if_t<std::is_integral<T>::value, int> f (T v) { return (int) v + 1; }
template <typename T> std::enable_if_t<!std::is_integral<T>::value, int> f (T v) { return (int) (v * 2); }
template <typename T> using ptr_t = T *;
template <typename T> ptr_t<T> g (T *p) { return p; }
int main () { int x = 0; std::printf ("%d %d %d\n", f (3), f (2.5), (int) (g (&x) == &x)); }
