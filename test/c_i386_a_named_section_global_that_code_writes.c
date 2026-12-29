/* i386 object: globals in a named data section that code reads and
   writes, and that hold addresses (a string, a function). The section
   gets its own .rel<name>, and the code's references name its section
   symbol. Linux's 16-bit setup keeps its video drivers this way (.videocards,
   walked from a start to an end symbol). The table is walked through the
   linker's __start_/__stop_ symbols, so a copy left elsewhere would not
   be seen. */
#include <stdio.h>

struct gadget {
    const char *name;
    int (*probe)(int);
    int hits;
    short lo, hi;
};

static int probe_a(int x) { return x + 1; }
static int probe_b(int x) { return x * 3; }

#define GADGET __attribute__((section("pxxgadgets"), used, aligned(4)))
static struct gadget g_a GADGET = { "alpha", probe_a, 0, 1, 2 };
static struct gadget g_b GADGET = { "beta", probe_b, 7, 3, 4 };

extern struct gadget __start_pxxgadgets[], __stop_pxxgadgets[];

int main(void)
{
    struct gadget *p;
    int n = 0;
    g_a.hits = 5;
    g_b.lo = 30;
    g_b.hi += g_a.hi;
    for (p = __start_pxxgadgets; p < __stop_pxxgadgets; p++, n++)
        printf("%s %d %d %d %d\n", p->name, p->probe(p->hits + p->lo), p->hits, p->lo, p->hi);
    printf("%d %d\n", n, (int)((char *)__stop_pxxgadgets - (char *)__start_pxxgadgets));
    return 0;
}
