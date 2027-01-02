/* one function type in different spellings is one type: no false mismatch in
   __builtin_types_compatible_p (Linux's __same_type) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <stdarg.h>
#define S(a, b) __builtin_types_compatible_p(__typeof__(a), __typeof__(b))
typedef int (*initcall_t)(void); typedef void *gp; typedef unsigned char u8; typedef unsigned int u32;
typedef struct { int a; } TS; struct O; enum E { E1, E2 = 5 }; union U { int i; };
typedef int arr4[4]; typedef int ft(void *, const void *); typedef void (*irq_t)(int, void *);
static int init1(void) { return 0; }
static int cmp(const void *a, const void *b) { return 0; }
static irq_t irq; static void h1(int a, void *b) {}
static u8 *(*fa)(u8 *, const u8 *, u32); static u8 *ff(u8 *a, const u8 *b, unsigned n) { return a; }
static void s1(TS a, struct O *b, enum E e, union U *u) {} static void (*ps1)(TS, struct O *, enum E, union U *);
static int m1(int a[][4], int n) { return 0; } static int (*pm1)(int (*)[4], int);
static int a4(arr4 x) { return 0; } static int (*pa4)(int *);
static void cb1(int (*c)(const void *, const void *), ft f) {} static void (*pcb)(int (*)(const void *, const void *), ft *);
static void v1(void *p) {} static void (*pv1)(void *); static void (*pi1)(int *); static void (*pg)(gp);
static const char *cs(const char *const p, int *restrict q, volatile int *r) { return p; }
static const char *(*pcs)(const char *, int *, volatile int *);
static long long ll(long double d, float f, signed char c, short s) { return 0; }
static long long (*pll)(long double, float, signed char, short);
static ft *getf(int x) { return 0; } static int (*(*pgetf)(int))(void *, const void *);
static inline __attribute__((always_inline)) int ai(int a) { return a; } static int (*pai)(int);
static int vf(const char *f, va_list ap) { return 0; } static int (*pvf)(const char *, va_list);
static int (*x1)(int), (*x2)(long), *(*x3)(char); static void (*arr[2])(int, void *);
struct ops { int (*open)(struct ops *, int); irq_t i; }; static int op(struct ops *o, int n) { return 0; } static struct ops oo;
int main(void) {
  printf("%d %d %d %d\n", S(&init1, initcall_t), S(&cmp, int (*)(const void *, const void *)), S(&h1, irq), S(&ff, fa));
  printf("%d %d %d %d\n", S(&s1, ps1), S(&m1, pm1), S(&a4, pa4), S(&cb1, pcb));
  printf("%d %d %d %d %d\n", S(&v1, pv1), S(pv1, pi1), S(pg, pv1), S(&cs, pcs), S(&ll, pll));
  printf("%d %d %d\n", S(&getf, pgetf), S(&ai, pai), S(&vf, pvf));
  printf("%d %d %d %d\n", S(x1, int (*)(int)), S(x2, int (*)(long)), S(x3, int *(*)(char)), S(arr[0], irq_t));
  printf("%d %d %d\n", S(&op, oo.open), S(oo.i, irq_t), S(&op, int (*)(struct ops *, long)));
  printf("%d\n", S(&qsort, void (*)(void *, size_t, size_t, int (*)(const void *, const void *))));
  printf("%d %d %d\n", S(&memcpy, void *(*)(void *, const void *, size_t)), S(&strlen, size_t (*)(const char *)), S(&printf, int (*)(const char *, ...)));
  printf("%d\n", S(&signal, void (*(*)(int, void (*)(int)))(int)));
  printf("%d %d %d\n", S(&atexit, int (*)(void (*)(void))), S(&malloc, void *(*)(size_t)), S(void (*)(u32), void (*)(unsigned)));
  return 0;
}
