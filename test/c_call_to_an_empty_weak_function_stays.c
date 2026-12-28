/* A call to a function whose body does nothing, or only returns a
   constant, folds away -- unless the function is a weak DEFINITION, which
   another object's strong one replaces at link time. Linux's
   sparse-vmemmap.c defines empty __weak vmemmap_set_pmd and a __weak
   vmemmap_check_pmd that returns 0; x86's init_64.c has the real ones. The
   call that writes the vmemmap's PMD was deleted, and the kernel faulted
   on the struct page of pfn 1 (boot attempts 19 to 22). Built with
   --emit-obj and linked by gcc against
   c_call_to_an_empty_weak_function_stays_def.c, whose strong definitions
   must be the ones called. */
#include <stdio.h>

int set_count;

void __attribute__((__weak__)) set_pmd(long *pmd, long v)
{
}

int __attribute__((__weak__)) check_pmd(long *pmd)
{
    return 0;
}

int main(void)
{
    long pmd = 0;
    set_pmd(&pmd, 0xe3);
    printf("%lx %d %d\n", pmd, check_pmd(&pmd), set_count);
    return 0;
}
