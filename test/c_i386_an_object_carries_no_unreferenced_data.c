/* i386 -fno-pic --emit-obj: what an object's .data and .bss keep.
   - small imported globals (od_a, od_b, od_c) take no .bss: every reference
     relocates against the import's symbol;
   - an external only called directly has no GOT slot and no .rel.data row;
     one whose address is taken (od_twice through od_fp) keeps both;
   - the runtime's unnamed fixed slots go when nothing names them;
   - a file-scope `register ... asm("esp")` (Linux's current_stack_pointer)
     defines no symbol, so two objects with it link;
   - live and dead literals side by side, and a wide literal (4-aligned).
   A gcc -m32 main (_main.c) links it and prints what it computed. */
#include <stdio.h>
#include <wchar.h>

register unsigned long current_stack_pointer asm("esp");

extern int od_a, od_b;
extern short od_c;
int od_twice(int x);
int od_inc(int x);
static int (*od_fp)(int) = od_twice;
static const char *od_dead(void) { return "this literal is never printed"; }
static const wchar_t od_w[] = L"wide";

int od_run(int k)
{
    unsigned long sp = current_stack_pointer;
    int r = od_a + od_b * 2 + od_c;
    if (k > 100) printf("%s\n", od_dead());
    r = od_inc(r);
    r += od_fp(k);
    printf("od %d %d %d\n", r, (int)wcslen(od_w), sp != 0);
    return r;
}
