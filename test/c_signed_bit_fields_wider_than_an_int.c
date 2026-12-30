/* signed bit-fields wider than an int divide and compare as signed
   compared with gcc */
#include <stdio.h>
struct { long long f : 40; long long g : 33; unsigned long long u : 40; long long h : 50; } x;
int main(void) { short s = -5; int i = 7; x.f = -129; x.f /= s; printf("%lld\n", (long long)x.f); x.f = -129; printf("%lld ", (long long)(x.f / s)); printf("%lld ", (long long)(x.f / i)); printf("%lld ", (long long)(x.f % i)); printf("%lld\n", (long long)(x.f / -5));
x.g = -129; printf("%lld %lld\n", (long long)(x.g / i), (long long)(x.g >> 2)); x.h = -1290; printf("%lld %lld %d\n", (long long)(x.h / i), (long long)(x.h % i), x.h < i); x.u = 1290; printf("%lld %d %d\n", (long long)(x.u / i), x.f < i, x.u > s); return 0; }
