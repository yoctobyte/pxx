#include <stdio.h>
typedef unsigned long long u64;
struct services {
  u64 (__attribute__((ms_abi)) *three)(u64 a, u64 b, u64 c);
  u64 (__attribute__((ms_abi)) *eight)(u64 a, u64 b, u64 c, u64 d,
                                        u64 e, u64 f, u64 g, u64 h);
  u64 (__attribute__((ms_abi)) *deref)(u64 *p, u64 add);
};
static u64 __attribute__((ms_abi)) three(u64 a, u64 b, u64 c) { return a * 100 + b * 10 + c; }
static u64 __attribute__((ms_abi)) eight(u64 a, u64 b, u64 c, u64 d, u64 e, u64 f, u64 g, u64 h)
{ return ((((((a * 10 + b) * 10 + c) * 10 + d) * 10 + e) * 10 + f) * 10 + g) * 10 + h; }
static u64 __attribute__((ms_abi)) deref(u64 *p, u64 add) { return *p + add; }
u64 use_services(struct services *s);
int main(void)
{
  struct services s = { three, eight, deref };
  printf("%llu\n", use_services(&s));
  return 0;
}
