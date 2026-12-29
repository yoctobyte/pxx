/* Built for i386, a static inline routine whose asm addresses memory
   rip-relative (x86-64 only) is refused only if something calls it: Linux's
   asm/asm.h rip_rel_ptr, included by the 16-bit setup code, is never
   called there. */
#include <stdio.h>

static inline __attribute__((unused)) void *where_on_x86_64(void *p)
{
	asm("leaq %c1(%%rip), %0" : "=r"(p) : "i"(p));
	return p;
}

static inline int scaled(int v)
{
	int r = v;
	asm("addl %1, %0" : "+r"(r) : "r"(v));
	asm("addl %1, %0" : "+r"(r) : "r"(v));
	return r;
}

int main(void)
{
	printf("%d %d\n", scaled(7), scaled(-2));
	return 0;
}
