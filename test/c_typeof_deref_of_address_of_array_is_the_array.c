/* typeof(*(&arr)) of an array object is the array type. `*` of a pointer to
   an array is built as its decay, `&arr + 0`, which typeof read as the
   element. Linux's per_cpu() on a uniprocessor build is
   `*({ ...; (__typeof_unqual__(*(&var)) *)(unsigned long)&var; })`, so
   `&per_cpu(cpu_worker_pools, cpu)[0]`, the first pool's address, loaded the
   pool's first bytes instead: workqueue_init_early passed a NULL pool and
   the kernel oopsed (boot attempt 20). main prints the sizes and whether
   each address is the element's, as gcc does. */
#include <stdio.h>

struct pool { int cpu, node, id; long pad[3]; };
static struct pool pools[2] = { { 7 }, { 8 } };

#define per_cpu(var, cpu) \
    (*({ (void)(cpu); (__typeof_unqual__(*(&(var))) *)((unsigned long)(&(var))); }))

int main(void)
{
    struct pool *first = &per_cpu(pools, 0)[0];
    struct pool *end = &per_cpu(pools, 0)[2];
    struct pool *p;
    int n = 0;
    for (p = &per_cpu(pools, 0)[0]; p < &per_cpu(pools, 0)[2]; p++)
        n += p->cpu;
    printf("%d %d %d %ld %d\n", (int)sizeof(typeof(*(&pools))), (int)sizeof(__typeof_unqual__(*(&pools))),
           first == &pools[0], (long)(end - first), n);
    return 0;
}
