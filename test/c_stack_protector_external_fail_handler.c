/* The guard and the failure handler for c_stack_protector_external_fail.c,
   compiled without the protector, in its own object so that the protected
   functions reach __stack_chk_fail as an external call.
   feature-c-toybox-size-gap-literal-headers-call-realign-no-regalloc */
#include <stdio.h>
#include <stdlib.h>

unsigned long __stack_chk_guard = 0x5a5a1234deadbeefUL;

void __stack_chk_fail(void)
{
    printf("stack smashed\n");
    fflush(stdout);
    exit(42);
}
