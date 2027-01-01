/* -fwrapv: an int result wraps before it is widened.
   bug-c-signed-int-overflow-does-not-wrap-when-widened-on-64-bit-targets */
#include <stdio.h>
int a = 0x7fffffff, b = 2, m = -0x7fffffff - 1, n = 50000; short s = 300; int t[4] = {1, 2, 3, 4};
long long mul(int p) { return p * 0x7fffffff; }
long long add(int p, int q) { return p + q; }
long long neg(int p) { return -p; }
long long shl(int p, int q) { return p << q; }
int main(void) {
  long long r = a + b, u = a * b, v = m - 1, w = n * n; double d = a + 1; unsigned x = 0x80000000u;
  printf("%lld %lld %lld %lld %.1f\n", r, u, v, w, d);
  printf("%lld %lld %lld %lld\n", mul(6), add(a, 1), neg(m), shl(3, 31));
  printf("%d %d %d\n", a + 1 < a, (a + 1) / 2, (long long)(a + b) == (long long)a + b);
  printf("%d %d %d\n", t[b - 1], t[(a + a) + 4], *(t + (b + b) - 1));
  printf("%lld %lld %u\n", (long long)(s * s * s * s), 5LL * (a + 1), x + 1);
  a += 1; b = -m; printf("%d %d %lld\n", a, b, (long long)(a - 1));
  return 0;
}
