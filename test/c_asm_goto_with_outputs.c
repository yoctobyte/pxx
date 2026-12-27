/* asm goto with outputs (gcc 11; Linux's unsafe_get_user and
   copy_from_kernel_nofault: lib/usercopy.c, strncpy_from_user.c,
   mm/maccess.c, fs/select.c, lib/iov_iter.c). The outputs hold on the
   fall-through and on the label path. Against gcc, -O0 and -O2. */
#include <stdio.h>
static int get(const int *p, int *out)
{
    int v;
    asm goto ("movl (%1), %0\n\t"
              "testl %0, %0\n\t"
              "js %l[neg]\n\t"
              : "=r"(v) : "r"(p) : "cc" : neg);
    *out = v;
    return 0;
neg:
    *out = v;
    return -1;
}
static int twice(int x)
{
    int a, b;
    asm goto ("movl %2, %0\n\t"
              "leal (%2,%2), %1\n\t"
              "cmpl $100, %1\n\t"
              "ja %l[big]\n\t"
              : "=&r"(a), "=&r"(b) : "r"(x) : "cc" : big);
    return a + b;
big:
    return -(a + b);
}
int main(void)
{
    int a = 5, b = -7, r1, r2, o1, o2;
    r1 = get(&a, &o1); r2 = get(&b, &o2);
    printf("%d %d %d %d | %d %d\n", r1, o1, r2, o2, twice(10), twice(60));
    return 0;
}
