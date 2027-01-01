/* A variadic function that returns a struct by value: a large one comes back
   through an address that takes the first argument word, a small one in
   registers, and va_arg must start at the right word for both. It was refused
   on windowed xtensa until C struct results were modelled there.
   bug-c-printf-traps-on-wasm32 (the row), feature-a-variadic-c-functions-on-the-windowed-xtensa-abi */
#include <stdarg.h>
#include <stdio.h>

struct big { int a, b, c, d, e; };
struct four { int a, b, c, d; };
struct two { short a, b, c; };
struct one { char a; };

static struct big mkbig(int n, ...) {
  struct big r = {0, 0, 0, 0, 0};
  va_list ap;
  int i, v;
  va_start(ap, n);
  for (i = 0; i < n; i++) { v = va_arg(ap, int); r.a = r.a * 10 + v; r.e = v; }
  r.b = n;
  va_end(ap);
  return r;
}
static struct big mkmix(const char *f, int k, ...) {
  struct big r = {0, 0, 0, 0, 0};
  va_list ap;
  va_start(ap, k);
  r.a = va_arg(ap, int);
  r.b = (int)(va_arg(ap, double) * 4);
  r.c = (int)(va_arg(ap, long long) >> 32);
  r.d = *va_arg(ap, const char *);
  r.e = k + f[0];
  va_end(ap);
  return r;
}
static struct four mkfour(int n, ...) {
  struct four r = {0, 0, 0, 0};
  va_list ap;
  va_start(ap, n);
  r.a = va_arg(ap, int); r.b = va_arg(ap, int); r.c = va_arg(ap, int); r.d = n;
  va_end(ap);
  return r;
}
static struct two mktwo(int n, ...) {
  struct two r;
  va_list ap;
  va_start(ap, n);
  r.a = (short)va_arg(ap, int); r.b = (short)va_arg(ap, int); r.c = (short)n;
  va_end(ap);
  return r;
}
static struct one mkone(int n, ...) {
  struct one r;
  va_list ap;
  va_start(ap, n);
  r.a = (char)(va_arg(ap, int) + n);
  va_end(ap);
  return r;
}

int main(void) {
  struct big (*p)(int, ...) = mkbig;
  struct big b = mkbig(3, 1, 2, 3);
  struct four f;
  struct two t;
  printf("%d %d %d\n", b.a, b.b, b.e);
  b = p(8, 1, 2, 3, 4, 5, 6, 7, 8);
  printf("%d %d %d\n", b.a, b.b, b.e);
  b = mkmix("x", 7, 11, 2.5, 0x1200000000LL, "q");
  printf("%d %d %d %d %d\n", b.a, b.b, b.c, b.d, b.e);
  f = mkfour(9, 21, 22, 23);
  printf("%d %d %d %d\n", f.a, f.b, f.c, f.d);
  t = mktwo(5, -3, 4);
  printf("%d %d %d\n", t.a, t.b, t.c);
  printf("%d\n", mkone(2, 40).a);
  return 0;
}
