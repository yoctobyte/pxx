/* gcc -m32 main for c_i386_a_call_through_a_global_pointer_is_one_operand.c,
   built with -DRP=3 when the object is -mregparm=3. */
#include <stdio.h>

#ifdef RP
#define CONV __attribute__((regparm(RP)))
#else
#define CONV
#endif

extern int calls;
CONV int cg_run(int x);
CONV int cg_swap(void);
CONV int cg_set(int v);

int main(void)
{
	int v = cg_run(5);
	int w = cg_swap();
	int z = cg_set(-3);
	printf("%d %d %d %d\n", v, calls, w, z);
	return 0;
}
