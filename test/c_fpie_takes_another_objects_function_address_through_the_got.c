/* -fPIE: the address of a function defined in another object (twice_of,
   compiled separately) is loaded through the GOT, `mov f@GOTPCREL(%rip)`,
   as gcc writes it, so the object links into a position-independent
   executable with no run-time relocation of its own (Linux's decompressor
   asserts there is none). */
#include <stdio.h>

extern int twice_of(int);
typedef int (*step_fn)(int);

static step_fn pick(int n) { return n ? twice_of : 0; }

int main(void)
{
	step_fn f = pick(1);
	printf("%d %d %d\n", f(21), twice_of(4), f == twice_of);
	return 0;
}
