/* A static routine whose inline asm the assembler in pxx does not encode is
   poisoned: its asm is dropped, and a call to it from code compiled for use
   must be refused. Static bodies are compiled after their callers, and a
   poisoned body that only looked empty was folded away as a call with no
   effect: both calls below compiled, silently without their asm. */
#include <stdio.h>

static void touch(int *p)
{
	asm volatile("frobnicate %0" : "+m"(*p));
}

static int bump(int *p)
{
	asm volatile("frobnicate %0" : "+m"(*p));
	return *p + 1;
}

static int via(int *p)
{
	return bump(p) * 2;
}

int main(void)
{
	int v = 5;
	touch(&v);
	printf("%d %d\n", v, via(&v));
	return 0;
}
