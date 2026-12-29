/* `(&f)(args)`, `(*f)(args)` and a statement expression or comma that
   yields &f call f directly, as gcc does, after the callee expression's
   side effects; Linux's static_call(name)(args) is
   `({ static void *k = &key; (&__SCT__name); })(args)`. A pointer variable
   is still called through. Built twice: run, and as an object whose
   indirect calls are counted (only via_pointer has one). */
#include <stdio.h>

int add3(int a, int b, int c) { return a + b + c; }
long twice(long x) { return 2 * x; }

static int seen;
static int mark(int v) { seen = seen * 10 + v; return v; }

int direct_amp(void) { return (&add3)(1, 2, 3); }
int direct_star(void) { return (*add3)(4, 5, 6); }
long direct_stmt(long x)
{
    return ({ static long *keep __attribute__((used)) = 0; (void)keep; (&twice); })(x);
}
int direct_comma(void) { return (mark(1), &add3)(mark(2), 0, 0); }
int via_pointer(int (*fp)(int, int, int)) { return fp(7, 8, 9); }

#ifndef NO_MAIN
int main(void)
{
    int r = direct_comma();
    printf("%d %d %ld %d %d %d\n", direct_amp(), direct_star(), direct_stmt(21), r,
           seen, via_pointer(add3));
    return 0;
}
#endif
