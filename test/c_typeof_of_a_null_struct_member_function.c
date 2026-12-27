/* extern typeof(*(((struct T *)0)->m)) f; declares a FUNCTION f (the
   member's pointee type), so (&f)(..) and ({ ..; (&f); })(..) call it.
   Linux's DECLARE_STATIC_CALL for kvm_x86_ops (arch/x86/events/intel/core.c
   through kvm_host.h). */
#include <stdio.h>
struct vcpu { int id; };
struct ops { void (*vcpu_blocking)(struct vcpu *); int (*get)(int, int); };
extern typeof(*(((struct ops *)0)->vcpu_blocking)) blk;
extern typeof(*(((struct ops *)0)->get)) getter;
void blk(struct vcpu *v) { v->id += 10; }
int getter(int a, int b) { return a * b; }
int main(void)
{
    struct vcpu v = { 1 };
    ({ static void *keep __attribute__((__used__)) = (void *)&getter; (&blk); })(&v);
    int r = ({ (&getter); })(6, 7);
    printf("%d %d\n", v.id, r);
    return 0;
}
