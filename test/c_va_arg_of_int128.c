/* va_arg of __int128: in registers, on the stack (16-aligned), and what follows it */
#include <stdio.h>
#include <stdarg.h>
typedef unsigned __int128 u128;
static void p(__int128 v) { printf(" %llx:%llx", (unsigned long long)((u128)v >> 64), (unsigned long long)v); }
static void f1(int a, ...) { va_list ap; va_start(ap, a); p(va_arg(ap, __int128)); printf(" %d", va_arg(ap, int)); p(va_arg(ap, u128)); printf(" %g", va_arg(ap, double)); p(va_arg(ap, __int128)); printf(" %d", va_arg(ap, int)); p(va_arg(ap, __int128)); printf(" %d\n", va_arg(ap, int)); va_end(ap); }
static void f2(int a, int b, int c, int d, int e, ...) { va_list ap; va_start(ap, e); p(va_arg(ap, __int128)); printf(" %d", va_arg(ap, int)); printf(" %d", va_arg(ap, int)); p(va_arg(ap, __int128)); printf(" %d\n", va_arg(ap, int)); va_end(ap); }
static void f3(int a, int b, int c, int d, int e, int f, int g, ...) { va_list ap; va_start(ap, g); p(va_arg(ap, __int128)); printf(" %d", va_arg(ap, int)); p(va_arg(ap, __int128)); printf(" %Lg", va_arg(ap, long double)); printf(" %d\n", va_arg(ap, int)); va_end(ap); }
static __int128 sum(int n, ...) { va_list ap, aq; __int128 s = 0; va_start(ap, n); va_copy(aq, ap); while (n--) s += va_arg(ap, __int128); s += va_arg(aq, __int128); va_end(ap); va_end(aq); return s; }
int main(void)
{
  __int128 x = ((__int128)1 << 100) + 7, y = -5, z = ((__int128)3 << 64) + 9;
  f1(1, x, 2, (u128)y, 2.5, z, 3, x + 1, 4);
  f2(1, 2, 3, 4, 5, x, 6, 7, y, 8);
  f3(1, 2, 3, 4, 5, 6, 7, z, 8, x, 1.5L, 9);
  p(sum(5, x, y, z, x, y)); printf("\n");
  return 0;
}
