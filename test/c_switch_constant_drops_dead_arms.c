/* A switch on a constant drops the arms no case reaches, as gcc does:
   Linux's cmpxchg is `switch (sizeof(*ptr))` with one asm per operand size
   -- each fits only its own size ("q" in cmpxchgb) -- and a default that
   calls __cmpxchg_wrong_size(), which nobody defines. Also: fallthrough
   into a live arm, a case range, a default before the matching case, and
   a non-constant switch beside them. Compared with gcc -O0.
   goal-compile-linux-tinyconfig */
#include <stdio.h>
extern void wrong_size_never_defined(void);
#define my_cmpxchg(ptr, old, new_)                                          \
({                                                                          \
    __typeof__(*(ptr)) __ret, __old = (old), __new = (new_);                \
    switch (sizeof(*(ptr))) {                                               \
    case 1: {                                                               \
        volatile unsigned char *__p = (volatile unsigned char *)(ptr);      \
        __asm__ volatile("lock cmpxchgb %2,%1"                              \
                         : "=a"(__ret), "+m"(*__p) : "q"(__new), "0"(__old) \
                         : "memory");                                       \
        break;                                                              \
    }                                                                       \
    case 4: {                                                               \
        volatile unsigned int *__p = (volatile unsigned int *)(ptr);        \
        __asm__ volatile("lock cmpxchgl %2,%1"                              \
                         : "=a"(__ret), "+m"(*__p) : "r"(__new), "0"(__old) \
                         : "memory");                                       \
        break;                                                              \
    }                                                                       \
    case 8: {                                                               \
        volatile unsigned long *__p = (volatile unsigned long *)(ptr);      \
        __asm__ volatile("lock cmpxchgq %2,%1"                              \
                         : "=a"(__ret), "+m"(*__p) : "r"(__new), "0"(__old) \
                         : "memory");                                       \
        break;                                                              \
    }                                                                       \
    default:                                                                \
        wrong_size_never_defined();                                         \
    }                                                                       \
    __ret;                                                                  \
})
static int classify(int v)
{
    switch (v) { case 1: return 10; case 2 ... 5: return 20; default: return 30; }
}
/* percpu's shape: a dead arm holding a switch of its own (its case and
   default are its own) and a zero-filled struct local (mm/vmalloc.c) */
struct pair { long a, b; };
static long nested(void)
{
    long r = 0;
    switch (sizeof(int)) {
    case 4: r = 4; break;
    case 8: { struct pair p = { 0 }; switch (r) { case 1: p.a = 1; break; default: p.b = 2; } r = p.a + p.b; break; }
    default: r = -1;
    }
    return r;
}
int main(void)
{
    int i = 5; unsigned char c = 7; long l = 9;
    int r1 = my_cmpxchg(&i, 5, 6);
    unsigned char r2 = my_cmpxchg(&c, 1, 2);
    long r3 = my_cmpxchg(&l, 9, 11);
    int t = 0;
    switch (3) { case 1: t += 1; case 3: t += 3; case 4: t += 4; break; case 5: t += 5; }
    switch (4) { case 2 ... 6: t += 100; break; default: t += 1000; }
    switch (7) { default: t += 10000; break; case 7: t += 20000; }
    printf("%d %d %d %d %ld %ld %d %d %d %ld\n", r1, i, r2, c, r3, l, t, classify(1), classify(4), nested());
    return 0;
}
