/* -mpreferred-stack-boundary=2 on i386: a call site reserves its argument
   block with sub/add esp and does not realign. Calls of every shape:
   variadic, regparm, a struct result (the callee pops its hidden pointer),
   a call nested in an argument, doubles and 64-bit integers. */
#include <stdio.h>
#include <stdarg.h>

struct pair { int a, b; };

static struct pair make(int a, int b) { struct pair p = {a, b}; return p; }
static int __attribute__((regparm(3))) three(int a, int b, int c) { return a * 100 + b * 10 + c; }
static long long wide(long long x, int s) { return x << s; }
static double half(double d) { return d / 2; }
static int sum(int n, ...)
{
	va_list ap; int s = 0;
	va_start(ap, n);
	while (n-- > 0) s += va_arg(ap, int);
	va_end(ap);
	return s;
}
static int deep(int n) { return n <= 0 ? 0 : n + deep(n - 1); }

int main(void)
{
	struct pair p = make(3, 4);
	int k;
	long long acc = 0;
	for (k = 0; k < 1000; k++)
		acc += three(k & 7, sum(2, k, 1), make(k, 2).b);
	printf("%d %d %d %lld %g %d %lld %d\n", p.a, p.b, three(1, 2, 3),
	       wide(5, 33), half(7.0), sum(4, 1, 2, 3, deep(10)), acc, deep(100));
	return 0;
}
