/* -O2 keeps a parameter in r14/r15 only when a loop reads or writes it
 * (RegcallSymUsedInLoop): outside a loop the save, load and restore cost more
 * bytes than the uses saved. Each shape here must compute what gcc computes;
 * the Makefile row also counts the params turned away (PXXDBG a.rcloop). */
#include <stdio.h>
static long fwd3(long a, long b, int c) { return a * 3 + b - c; }          /* no loop: turned away */
static long sum_for(long n, long k) { long s = 0; for (long i = 0; i < n; i++) s += i * k; return s; }
static long sum_while(long n, long step) { long s = 0; while (n > 0) { s += n; n -= step; } return s; }
static long dw(long n, long m) { long s = 1; do { s = s * 3 % m; n--; } while (n > 0); return s; }
static long fib(long n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }   /* no loop: turned away */
static long mix(long a, long b) { long s = a; if (b > 3) s += b; for (int i = 0; i < 4; i++) s += a; return s; }
int main(void) {
  printf("%ld %ld %ld %ld %ld %ld\n", fwd3(5, 7, 2), sum_for(10, 3), sum_while(20, 3), dw(9, 1000003), fib(20), mix(6, 9));
  return 0;
}
