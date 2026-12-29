/* gcc -m32 side of c_i386_a_regparm_call_needs_no_argument_block.c, which is
   built with -mregparm=3. Only the two calls into it are regparm: built with
   the flag, this side would call libc's putchar with a register argument. */
#include <stdio.h>

__attribute__((regparm(3))) int rp_run(int x);
__attribute__((regparm(3))) int rp_trace(int i);

int main(void)
{
    int r = rp_run(4);
    int i;
    printf("%d", r);
    for (i = 0; i < 7; i++)
        printf(" %d", rp_trace(i));
    printf("\n");
    return 0;
}
