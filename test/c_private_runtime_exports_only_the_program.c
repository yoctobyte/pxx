/* --private-runtime: the object's runtime is LOCAL and exports nothing, so
   its global surface is the program's own: GRUB's gensyminfo.sh takes every
   defined global of a module as its export, and every pxx module "defined"
   PXXAlloc, HeapMmap, the stdarg helpers and the rest (moddep.lst: "is
   duplicated"). A static and an unused static inline stay out, and so does the
   external only the unused inline calls (nm -u). The row checks nm. */
#include <stdarg.h>
void never_defined(int);
static inline void unused_helper(int x) { never_defined(x); }
static int twice(int x) { return 2 * x; }
int sum(int n, ...)
{
    va_list ap;
    int s = 0;
    va_start(ap, n);
    for (int i = 0; i < n; i++) s += va_arg(ap, int);
    va_end(ap);
    return twice(s);
}
int answer(void) { return sum(3, 1, 2, 4); }
