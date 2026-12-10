// x op= c, c a class with a conversion function: the built-in compound
// assignment through the conversion, as x op c already was (gcc
// tree-ssa-uninit's bb->flags |= ft_reachable, an auto_bb_flag; C error).
#include <stdio.h>
template <typename T> struct F { T v; F (T x) : v (x) {} operator T () const { return v; } };
struct G { int g; operator int () const { return g; } };
int main () {
  F<int> f (6); G g = { 3 };
  int x = 1;
  x |= f; x += g; x <<= G{1}; x -= f;
  long y = 100; y /= g; y %= f;
  printf ("%d %d %ld\n", x, x & f, y);
  return 0;
}
