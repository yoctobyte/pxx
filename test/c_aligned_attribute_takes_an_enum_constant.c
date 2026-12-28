/* __attribute__((aligned(N))) where N names an enum constant. Linux's
   struct pool_workqueue is `__aligned(1 << WORK_STRUCT_PWQ_SHIFT)`, an enum
   member: the lexer evaluates attribute arguments and read the unknown name
   as 0, so the shift was 1 and the struct kept its natural alignment 8
   (gcc: 256). kmem_cache aligns to __alignof__, and init_pwq's BUG_ON on
   the pointer's low bits fired at boot. main prints alignments and sizes,
   and a member alignment through an enum, as gcc does. */
#include <stdio.h>

enum work_bits { PWQ_SHIFT = 8, LINE = 64 };

struct pw {
    void *pool;
    int refcnt;
    long x[3];
} __attribute__((__aligned__(1 << PWQ_SHIFT)));

struct holder {
    char c;
    int v __attribute__((aligned(LINE)));
};

int main(void)
{
    printf("%d %d %d %d\n", (int)__alignof__(struct pw), (int)sizeof(struct pw),
           (int)__alignof__(struct holder), (int)__builtin_offsetof(struct holder, v));
    return 0;
}
