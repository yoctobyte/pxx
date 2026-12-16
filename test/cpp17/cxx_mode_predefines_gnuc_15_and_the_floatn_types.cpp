// C++ mode is g++ 15.2's: __GNUC__ 15, __GNUC_MINOR__ 2. The preprocessor's
// own 2.7 (chosen for C) held in C++ too, so code saw a gcc older than 5:
// fmt's bundled googletest used `std::has_trivial_copy_constructor<T>`,
// gone from libstdc++, and gcc's sources computed GCC_VERSION 2007. With
// 15, glibc's headers use the TS 18661-3 types (_Float32, _Float64, ...)
// as g++'s keywords: math.h's sqrtf64 and the rest.
#include <cmath>
#include <cstdio>
#include <type_traits>
#define GCC_VERSION (__GNUC__ * 1000 + __GNUC_MINOR__)
#if __GNUC__ < 5
#error "a gcc older than 5"
#endif
namespace gv {
_Float64 twice (_Float64 x) { return x * 2; }
int run () {
  _Float32 f = 1.5f;
  _Float64 d = sqrtf64 (16.0);
  _Float32x e = 0.25;
  std::printf ("%d %d.%d.%d %d %g %g %g %g\n", GCC_VERSION, __GNUC__, __GNUC_MINOR__, __GNUC_PATCHLEVEL__,
               (int) (sizeof (_Float32) * 100 + sizeof (_Float64) * 10 + sizeof (_Float32x)), (double) f, (double) d,
               (double) e, (double) twice (3));
  return 0;
}
}
int main () { return gv::run (); }
