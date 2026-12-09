// va_arg (a type operand of __builtin_va_arg), a va_list local handed to
// vprintf (__gnuc_va_list, spelled through __builtin_va_list), a va_list *
// and va_copy: gcc c-common.cc, pretty-print.cc, the analyzer warn() path.
#include <stdarg.h>
#include <stdio.h>
struct P { int k; void out(const char *f, va_list *ap) { vprintf(f, *ap); } };
static int vs(int n, va_list ap) { int s = 0; va_list c; va_copy(c, ap); for (int i = 0; i < n; i++) s += va_arg(c, int); va_end(c); return s; }
static void pr(const char *f, ...) { va_list ap; va_start(ap, f); P p{1}; p.out(f, &ap); va_end(ap); }
static int sum(int n, ...) { va_list l; va_start(l, n); int r = vs(n, l); va_end(l); return r; }
int main() { pr("%d-%s\n", 4, "x"); printf("%d\n", sum(3, 1, 2, 3)); }
