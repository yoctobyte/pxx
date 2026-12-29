/* A function-pointer type with a parameter that is itself a function pointer:
   the inner parameter list replaced the outer one, so arguments went to the
   wrong registers or unconverted. */
#include <stdio.h>
struct P { double x, y; };
static long two(void *p, unsigned long n) { return n + (p != 0); }
static int var(const char *f, ...) { return f[0]; }
static void none(void) { }
static double a1(double d, int i, long (*cb)(void *, unsigned long), double e) { return d + i * 10 + cb(0, 5) * 100 + e * 1000; }
static double a2(float f, long (*cb)(void *, unsigned long), float g, int k) { return f + cb(&f, 1) * 10 + g * 100 + k * 1000; }
static double a3(struct P p, void (*cb)(void), struct P q) { cb(); return p.x + p.y * 10 + q.x * 100 + q.y * 1000; }
static double a4(int (*cb)(const char *, ...), float f, short s) { return cb("a", 1) + f + s; }
static double a5(double (*cb)(double, int, long (*)(void *, unsigned long), double), double d) { return cb(d, 1, two, 2); }
static long a6(char c, long (*cb)(void *, unsigned long), long (*cc)(void *, unsigned long), unsigned char d, long long e) { return c + cb(0, 2) + cc(0, 3) + d + e; }
typedef double (*T1)(double, int, long (*)(void *, unsigned long), double);
struct S { double (*f)(float, long (*cb)(void *, unsigned long), float, int); double (*g)(struct P, void (*)(void), struct P); };
static double viaparam(double (*h)(int (*)(const char *, ...), float, short)) { return h(var, 2.5, 3); }
int main(void) {
  T1 t = a1; struct S s = { a2, a3 }, *ps = &s; struct P p = { 1, 2 }, q = { 3, 4 };
  double (*l)(double (*)(double, int, long (*)(void *, unsigned long), double), double) = a5;
  long (*m)(char, long (*)(void *, unsigned long), long (*)(void *, unsigned long), unsigned char, long long) = a6;
  printf("%g %g\n", t(1.5, 2, two, 3), (*t)(1, 2.9, two, 3));
  printf("%g %g\n", s.f(1.5, two, 2, 3.7), ps->f(1, two, 2.5, 3));
  printf("%g %g\n", ps->g(p, none, q), viaparam(a4));
  printf("%g %ld\n", l(a1, 7), m(300, two, two, 257, 1LL << 40));
  return 0; }
