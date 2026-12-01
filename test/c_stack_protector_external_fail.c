/* -fstack-protector-strong -mstack-protector-guard=global with
   __stack_chk_fail in ANOTHER object (as in Rainyday's kernel), so the
   failure call is an external one. Its handler
   (c_stack_protector_external_fail_handler.c) prints and exits 42. Two
   shapes, because the x86-64 code generator emits the call two ways:
   caller() makes other calls, so its depth is counted and the failure call
   is a bare `call` (the Makefile row also builds it under PXXDBG=x.rspcheck,
   which traps if that call is misaligned); leaf() makes none, so the call
   gets an `and rsp, -16` first. Argument 1 overflows caller(), 2 overflows
   leaf(), anything else stays in bounds.
   feature-c-toybox-size-gap-literal-headers-call-realign-no-regalloc */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

volatile int len;

int caller(void)
{
    char buf[16];
    memset(buf, 'A', (size_t)len);
    return buf[0] + (int)strlen("x");
}

int leaf(void)
{
    char buf[16];
    char *p = buf;
    int n = len;
    while (n > 0) { *p = 'B'; p++; n--; }
    return buf[0];
}

int main(int argc, char **argv)
{
    int which = argc > 1 ? atoi(argv[1]) : 0;
    len = 16;
    printf("in bounds %d %d\n", caller(), leaf());
    fflush(stdout);
    len = 64;
    if (which == 1) printf("caller %d\n", caller());
    if (which == 2) printf("leaf %d\n", leaf());
    return 0;
}
