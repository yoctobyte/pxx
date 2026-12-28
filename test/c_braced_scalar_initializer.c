/* Braces around a scalar's one initializer (C11 6.7.9p11), `int q = { 5 };`
   and `T *p = { &x };`, at file scope, static in a block and automatic.
   The scalar paths read the braces as an aggregate and skipped it: the
   variable was 0 (garbage in a block). Linux's apic_driver() puts
   `static const struct apic *__apicdrivers_x = { &x }` in a section, and the
   APIC probe read a NULL entry. A typedef'd array and a vector keep their
   aggregate meaning, and `{ (1, 2) }` is the comma expression. */
#include <stdio.h>

typedef int A3[3];
typedef int v4 __attribute__((vector_size(16)));
struct drv { int id; };

static struct drv flat = { 7 };
static const struct drv *table_entry __attribute__((used, section(".mydrivers"))) = { &flat };
static int gi = { 5 };
long gl = { -6 };
const char *gs = { "str" };
A3 ga = { 4 };
v4 gv = { 3 };

int main(void)
{
    static int *sp = { &gi };
    static long sl = { 9 };
    int q = { 11 };
    int *p = { &gi };
    int c = { (1, 2) };
    A3 la = { 6 };
    v4 lv = { 8 };
    printf("%d %d %ld %s %d %d %d\n", table_entry ? table_entry->id : 0, gi, gl, gs ? gs : "null",
           ga[0] + ga[1], gv[0] + gv[1], *sp);
    printf("%ld %d %d %d %d %d\n", sl, q, *p, c, la[0] + la[2], lv[0] + lv[3]);
    return 0;
}
