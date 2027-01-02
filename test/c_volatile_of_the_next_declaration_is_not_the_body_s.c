/* A `volatile` in the declaration after a function body is not that body's.

   pxx drops the word in the lexer and marks the token after it, and a body
   that mentions volatile keeps every reload and no resident registers. The
   scan ran one token past the body's `}`, onto the next declaration's first
   token: `static long f(...) { ... } volatile long vin;` made f a volatile
   body, and its loop parameter stayed in the frame.

   Row c_volatile_next_decl reads PXXDBG a.reload: f and h are not volatile
   bodies, g (a volatile local) and k (a cast to volatile at the end) are. */
#include <stdio.h>

static long f(long n)
{
	long s = 0;
	for (long i = 0; i < n; i++) s += i;
	return s;
}
volatile long vin = 5;

static long g(long n)
{
	volatile long s = 0;
	for (long i = 0; i < n; i++) s += i;
	return s;
}
static volatile int vflag = 1;

static long h(long n)
{
	return n * 3;
}
static volatile long vlast = 7;

static long k(long *p)
{
	return *(volatile long *)p;
}

int main(void)
{
	long x = 4;
	printf("%ld %ld %ld %ld %d %ld\n", f(vin), g(vin), h(vin), k(&x), vflag, vlast);
	return 0;
}
