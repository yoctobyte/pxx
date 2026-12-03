/* typeof of a struct TYPE NAME is that struct. pxx's typeof(type-name) arm
   kept the kind (record) but not which record, so `typeof(struct ue) v =
   {3, 4}` was laid out as nothing -- sizeof 8, every member read 0, silently
   -- and __same_type(*p, typeof(struct ue)) answered 0, which fired i915's
   container_of_user() BUILD_BUG_ON (i915_gem_context.c). A struct, a
   pointer to it, a union, a typedef'd struct, and typeof_member. Same output
   as gcc. bug-c-typeof-of-a-struct-type-name-loses-the-struct */
#include <stdio.h>

struct ue { int next; long w; };
union un { int i; char c[12]; };
typedef struct ue UE;
struct lb { struct ue base; int n; };

#define typeof_member(T, m) typeof(((T *)0)->m)
#define __same_type(a, b) __builtin_types_compatible_p(typeof(a), typeof(b))
#define container_of_user(ptr, type, member) ({ \
    _Static_assert(__same_type(*(ptr), typeof_member(type, member)) || __same_type(*(ptr), void), "type"); \
    (type *)(void *)(ptr); })

int main(void)
{
    typeof(struct ue) v = { 3, 4 };
    typeof(struct ue) *p = &v;
    typeof(union un) u;
    typeof(UE) t = { 5, 6 };
    struct lb l = { { 7, 8 }, 9 };
    struct ue *base = &l.base;
    struct lb *ext = container_of_user(base, typeof(*ext), base);

    u.i = 0x41424344;
    printf("%d %ld %d %d\n", v.next, p->w, (int)sizeof(typeof(struct ue)), (int)sizeof v);
    printf("%d %d %d\n", (int)sizeof u, (int)sizeof(typeof(union un)), u.c[0] == 0x44);
    printf("%d %ld %d\n", t.next, t.w, (int)sizeof t);
    printf("%d %d %d %d\n", __same_type(*base, typeof_member(struct lb, base)), __same_type(*base, typeof(struct ue)),
           __same_type(v, UE), __same_type(*base, typeof(union un)));
    printf("%d\n", ext->n);
    return 0;
}
