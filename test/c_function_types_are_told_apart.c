/* _Generic and __builtin_types_compatible_p took any two function types for
   the same: bug-c-function-types-match-whatever-their-parameters */
#include <stdio.h>
#include <stddef.h>
typedef int (*FL)(long); typedef int (*FLL)(long long); typedef void (*CB)(int, FL); typedef unsigned long ul; struct A { int x; }; struct B { int x; };
int fl(long x); int fll(long long x); int fi(int x); unsigned fu(int); int fv(const char *, ...); int fa(int a[], int n); void fcb(int g(int)); int fe(); void fv0(void);
int (*pl)(long); int (*pll)(long long); int (**ppl)(long); void (*pv)(char *); void (*pcv)(const char *); FL tab[3]; struct S { FL l; FLL ll; int (*v)(const char *, ...); } s, *ps = &s;
FL getl(void); CB cb; char *(*pcs)(const char *, size_t); int (*psa)(struct A *); int (*psb)(struct B *);
#define T(e) _Generic((e), int (*)(long): 1, int (*)(long long): 2, int (*)(int): 3, unsigned (*)(int): 4, int (*)(const char *, ...): 5, \
  void (*)(char *): 6, void (*)(const char *): 7, int (*)(int *, int): 8, void (*)(int, int (*)(long)): 9, char *(*)(const char *, ul): 10, \
  int (*)(struct A *): 11, int (*)(struct B *): 12, int (**)(long): 13, void (*)(void): 14, void *: 15, int *: 16, default: 0)
#define S(a, b) __builtin_types_compatible_p(__typeof__(a), __typeof__(b))
int main(void) {
  printf("%d %d %d %d %d %d %d\n", T(fl), T(fll), T(fi), T(fu), T(fv), T(fa), T(fv0));
  printf("%d %d %d %d %d %d\n", T(pl), T(pll), T(pv), T(pcv), T(pcs), T(cb));
  printf("%d %d %d %d %d %d\n", T(&fl), T(&fll), T(*pll), T(**pl), T(psa), T(psb));
  printf("%d %d %d %d %d %d %d\n", T(tab[1]), T(s.l), T(ps->ll), T(s.v), T(getl()), T((FLL)0), T(*ppl));
  printf("%d %d %d\n", T(1 ? pl : 0), T((void *)0), 1);
  printf("%d %d %d %d\n", S(pl, pll), S(pl, pl), S(pv, pcv), S(psa, psb));
  printf("%d %d %d\n", S(long *, long long *), S(int (*)(int, ...), int (*)(int)), S(int (*)(), int (*)(int)));
  printf("%d %d %d\n", S(long (*)(void), long long (*)(void)), S(int (*)(int *), int (*)(unsigned *)), S(int (*)(int *), int (*)(int[])));
  printf("%d %d %d\n", S(FL, int (*)(long)), S(CB, void (*)(int, FL)), S(CB, void (*)(int, FLL)));
  printf("%d %d %d\n", S(int (*)(const int), int (*)(int)), S(&fl, pl), S(&fl, pll));
  return 0;
}
