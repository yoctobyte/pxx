/* A signed 64-bit value shifted right by an unsigned 64-bit count keeps its
   sign: the count's type has no part in the shift. i386, arm32 and riscv32
   shifted in zeros. bug-c-a-signed-shift-by-an-unsigned-count-loses-the-sign */
#include <stdio.h>
typedef unsigned long long ull;
typedef long long ll;
#define N __attribute__((noinline))
N ull masked(ull a, short c) { return (ull)((ll)(a & ~0ull) >> ((ull)c & 63)); }
N ull diff(ull a, ull b, ull c) { return (ull)((ll)(a - b) >> (c & 63)); }
N ll var(ll x, ull c) { return x >> (c & 63); }
N ll constant(ll x) { return x >> 40ull; }
N ll assign(ll x, ull c) { x >>= c; return x; }
N ll narrow(int x, ull c) { return x >> c; }
N ull logical(ull x, ll c) { return x >> c; }
N ull logical2(ll x, ll c) { return (ull)x >> c; }
int main(void) {
  ull a = 0x8000e8ca43490007ull;
  ull c;
  for (c = 0; c < 64; c += 9)
    printf("%llx %llx %llx %llx %llx %llx %llx\n", masked(a, c), diff(a, 1, c), (ull)var((ll)a, c),
           (ull)assign((ll)a, c), (ull)narrow(-77777, c & 31), logical(a, c), logical2((ll)a, c));
  printf("%llx %llx\n", (ull)constant((ll)a), (ull)constant(1ll << 50));
  return 0;
}
