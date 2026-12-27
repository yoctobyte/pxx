/* An always_inline function whose asm takes a pointer PARAMETER as an "i"
   operand, called with an address constant: Linux's rip_rel_ptr(p),
   `leaq %c1(%%rip), %0` with "i"(p), called as rip_rel_ptr(&gdt),
   RIP_REL_REF(x)'s rip_rel_ptr(&(x)), rip_rel_ptr(_text), a function (vc_no_ghcb) and
   rip_rel_ptr((void *)(unsigned long)&gdt_page). Each call gets a copy with
   the argument in the "i" operand (placed at the end of the file, past the
   global's declaration); the "=r"(p) output keeps the parameter. */
#include <stdio.h>
static inline __attribute__((__always_inline__)) void *rip_rel_ptr(void *p)
{
    asm("leaq %c1(%%rip), %0" : "=r"(p) : "i"(p));
    return p;
}
#define RIP_REL_REF(var) (*(typeof(&(var)))rip_rel_ptr(&(var)))
static int use(void);
static int handler(void) { return 5; }
int gdt[4] = { 1, 2, 3, 4 };
long cnt = 40;
char text[16] = "hello";
struct page { long a, b; } gdt_page = { 7, 8 };
int main(void)
{
    int *g = rip_rel_ptr(&gdt);
    RIP_REL_REF(cnt) += 2;
    struct page *gp = rip_rel_ptr((void *)(unsigned long)&gdt_page);
    printf("%d %d %ld %d\n", g == gdt, g[2], cnt, (int *)rip_rel_ptr(&gdt[1]) == &gdt[1]);
    int (*h)(void) = rip_rel_ptr(handler);
    printf("%s %ld %d %d\n", (char *)rip_rel_ptr(text), gp->b, use(), h());
    return 0;
}
static int use(void) { return *(int *)rip_rel_ptr(&gdt[3]); }
