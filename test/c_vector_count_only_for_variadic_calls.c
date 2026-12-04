/* SysV AL (the vector-register count) is set only for a variadic or
 * unprototyped callee, as gcc does (X64CallNeedsAl). Variadic calls with
 * doubles, through a variadic and a plain function pointer, an unprototyped
 * K&R definition, a (void) function, vprintf. Expected output is gcc's. */
#include <stdio.h>
#include <stdarg.h>
static double sumd(int n, ...) { va_list ap; double s = 0; va_start(ap, n); for (int i = 0; i < n; i++) s += va_arg(ap, double); va_end(ap); return s; }
int unproto();
static void vprint(const char *f, ...) { va_list ap; va_start(ap, f); vprintf(f, ap); va_end(ap); }
static int two(int a, double b) { return a + (int)(b * 10); }
static int none(void) { return 5; }
typedef double (*vfp)(int, ...);
typedef int (*pfp)(int, double);
int main(void) {
  vfp v = sumd; pfp p = two;
  printf("%g %g %d %d %d\n", sumd(3, 1.5, 2.5, 3.0), v(2, 0.25, 0.5), two(3, 1.25), p(4, 2.5), none());
  printf("%d %s %.3f\n", unproto(3, 4), "s", 2.0 / 3);
  char buf[64]; snprintf(buf, sizeof buf, "%d-%.1f-%ld", 7, 8.5, 9L); puts(buf);
  vprint("%.2f %d %.2f\n", 1.25, 3, 4.5);
  return 0;
}
int unproto(a, b) int a, b; { return a * 10 + b; }
