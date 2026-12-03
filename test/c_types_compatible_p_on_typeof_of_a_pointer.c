/* __builtin_types_compatible_p(typeof(e), T *) where e is a pointer. pxx keyed
   a pointer that came whole from a typeof (or a typedef) differently from a
   written `T *`, so every such test answered 0, and i915's px_used()
   (__builtin_choose_expr over two such tests) picked the `(void)0` arm and
   stopped with IR_UNSUPPORTED. A member, a local, an address, a mismatch, a
   const pointee (which counts) and a const pointer (which does not), a
   typedef'd pointer, void pointers, and the i915 shape. Same output as gcc.
   bug-c-types-compatible-p-on-typeof-of-a-pointer-answers-0 */
#include <stdio.h>

struct pt { int used; int base; };
struct pd { struct pt pt; void **entry; };
struct pp { struct pd *pd; };
typedef struct pd *PD;

#define TC(a, b) __builtin_types_compatible_p(a, b)
#define CH(x, type, expr, other) __builtin_choose_expr(TC(typeof(x), type) || TC(typeof(x), const type), \
                                                       ({ type __x = (type)(x); expr; }), other)
#define px_pt(px) CH(px, struct pt *, __x, CH(px, struct pd *, &__x->pt, (void)0))
#define px_used(px) (&px_pt(px)->used)

static void inc(int *p) { (*p)++; }

int main(void)
{
    struct pd d = { { 4, 5 }, 0 };
    struct pp p = { &d };
    struct pp *pp = &p;
    struct pd *lp = &d;
    const struct pd *clp = &d;
    struct pd *const lpc = &d;
    PD td = &d;
    void *v = &d;
    const void *cv = &d;

    printf("%d %d %d %d %d\n", TC(typeof(pp->pd), struct pd *), TC(typeof(p.pd), struct pd *),
           TC(typeof(lp), struct pd *), TC(typeof(&d.pt), struct pt *), TC(typeof(pp->pd), struct pt *));
    printf("%d %d %d %d\n", TC(typeof(lp), const struct pd *), TC(typeof(clp), const struct pd *),
           TC(typeof(clp), struct pd *), TC(typeof(lpc), struct pd *));
    printf("%d %d %d %d\n", TC(PD, struct pd *), TC(typeof(td), struct pd *), TC(typeof(td), PD),
           TC(PD, struct pt *));
    printf("%d %d %d %d\n", TC(typeof(v), void *), TC(typeof(cv), const void *), TC(typeof(v), const void *),
           TC(typeof(v), struct pd *));
    inc(px_used(pp->pd));
    inc(px_used(&d.pt));
    inc(px_used(clp));
    printf("%d\n", d.pt.used);
    return 0;
}
