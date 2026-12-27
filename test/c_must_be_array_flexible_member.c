/* Linux's __must_be_array(p->flex) in struct_size(p, flex, n): typeof of a
   flexible array member is the incomplete array type T[], not T *, also
   for a flexible array of pointers (lib/rhashtable.c's buckets[]).
   And __builtin_extract_return_addr, the identity on x86 (vsprintf %pS). */
#include <stdio.h>
#define __same_type(a, b) __builtin_types_compatible_p(typeof(a), typeof(b))
#define __is_array(a) (!__same_type((a), &(a)[0]))
struct lh;
struct bt { unsigned size; struct lh *buckets[]; };
struct bi { unsigned size; int v[]; };
struct b3 { unsigned size; struct lh *fixed[4]; char *cs[]; };
static __attribute__((noinline)) int ra(void)
{
    void *r = __builtin_extract_return_addr(__builtin_return_address(0));
    return r == __builtin_return_address(0);
}
int main(void)
{
    struct bt *t = 0; struct bi *i = 0; struct b3 *b = 0;
    int *pp = 0;
    printf("%d %d %d %d\n", __is_array(t->buckets), __is_array(i->v), __is_array(b->fixed),
           __is_array(b->cs));
    printf("%d %d %d\n", __is_array(pp), (int)sizeof(struct bt), ra());
    return 0;
}
