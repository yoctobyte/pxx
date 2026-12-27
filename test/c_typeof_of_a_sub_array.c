/* typeof(a[i]) of a multi-dim array is the array of the dims left, not a
   pointer: Linux's ARRAY_SIZE(kmalloc_caches[KMALLOC_NORMAL]) (an array of
   an array typedef) failed __must_be_array in mm/slab_common.c. */
#include <stdio.h>
struct kmem_cache { int x; };
typedef struct kmem_cache *kmem_buckets[14];
extern kmem_buckets kmalloc_caches[4];
kmem_buckets kmalloc_caches[4];
int a[4][14];
long c3[2][3][5];
struct holder { short m[3][7]; } h;
int *p;
struct kmem_cache sc[2][3];
#define __is_array(x) (!__builtin_types_compatible_p(typeof(x), typeof(&(x)[0])))
#define ARRAY_SIZE(arr) (sizeof(arr) / sizeof((arr)[0]))
_Static_assert(__is_array(kmalloc_caches[1]), "typedef sub-array");
_Static_assert(__is_array(a[1]), "plain 2d");
_Static_assert(__is_array((a[1])) && !__builtin_types_compatible_p(typeof((a[1])), int *), "parenthesised");
_Static_assert(__is_array(c3[1]) && __is_array(c3[1][2]), "3d");
_Static_assert(__is_array(h.m[2]), "member");
_Static_assert(!__is_array(p), "pointer");
int main(void)
{
    typeof(a[2]) row;
    typeof(c3[0]) plane;
    typeof(sc[1]) srow;
    srow[2].x = 5; sc[1][1] = srow[2];
    printf("%d %d %d %d %d\n", (int)ARRAY_SIZE(kmalloc_caches[1]), (int)ARRAY_SIZE(a[3]),
           (int)ARRAY_SIZE(c3[1]), (int)ARRAY_SIZE(c3[1][0]), (int)ARRAY_SIZE(h.m[1]));
    printf("%d %d %d\n", (int)sizeof(row), (int)sizeof(plane),
           __builtin_types_compatible_p(typeof(a[1][2]), int));
    printf("%d %d %d\n", (int)sizeof(srow), sc[1][1].x, (int)ARRAY_SIZE(sc[0]));
    return 0;
}
