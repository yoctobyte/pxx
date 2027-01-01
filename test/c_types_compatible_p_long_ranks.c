/* bug-c-types-compatible-p-says-long-and-long-long-are-the-same */
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#define C(a, b) printf("%d", __builtin_types_compatible_p(a, b))
typedef long L; typedef long long LL; typedef int A[3]; struct s { long a; long long b; unsigned long *p; } x; long l; long long ll; int i; unsigned long f(void);
int main(void) {
  C(long, long long); C(long *, long long *); C(unsigned long, unsigned long long); C(L, LL); C(L, long); C(LL, long long); C(const long, long); C(long int, long); C(long long int, signed long long);
  printf("\n"); C(typeof(l), long); C(typeof(ll), long); C(typeof(ll), long long); C(typeof(x.a), long); C(typeof(x.b), long long); C(typeof(&l), long *); C(typeof(&ll), long *); C(typeof(x.p), unsigned long *); C(typeof(*x.p), unsigned long); C(typeof(f()), unsigned long);
  printf("\n"); C(typeof(l + 1), long); C(typeof(i + 1), int); C(typeof((long)i), long); C(typeof(sizeof 1), size_t); C(int64_t, typeof((int64_t)0)); C(uint64_t, size_t); C(int, long); C(int *, long *); C(unsigned, unsigned long); C(typeof(i), long);
  printf("\n"); C(long double, double); C(long double, long double); C(long[3], long long[3]); C(long[3], long[3]); C(char, signed char); C(short, int); C(void *, void *); C(typeof(1L), long); C(typeof(1LL), long); C(intptr_t, long); C(ptrdiff_t, typeof(&l - (long *)x.p));
  printf("\n"); return 0; }
