/* A macro argument holding __COUNTER__ is expanded once per call, as in gcc
   (C 6.10.3.1), however often the parameter is used. LinuxKPI's
   rcu_dereference_check declares `__typeof(*p) *n` and returns `n`, with n =
   rcu_check_<__COUNTER__>: expanded per use, the two were different names
   (drm's dma-resv.c, sched_entity.c).
   bug-c-a-macro-argument-with-counter-expands-once-per-use */
#include <stdio.h>

#define CAT1(x, y) x ## y
#define CAT(x, y) CAT1(x, y)
#define VN(n) CAT(CAT(rcu_, n), CAT(_, __COUNTER__))
#define USE(p, n) ({ int n = (p); n + 0 * sizeof(#n); })
#define CHK(p) USE((p), VN(check))
#define TWICE(x) ((x) * 100 + (x))

int main(void)
{
    int a = CHK(5);
    int b = CHK(6);
    printf("%d %d\n", a, b);
    printf("%d\n", TWICE(__COUNTER__));
    printf("%d\n", TWICE(__COUNTER__));
    printf("%d\n", __COUNTER__);
    return 0;
}
