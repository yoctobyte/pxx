/* `REG;` and `(void)REG;` on a volatile object read it, value used or not
   (C11 6.7.3p7). The object sits on a page of its own without access rights;
   every read faults once and the handler counts it. */
#include <signal.h>
#include <stdio.h>
#include <sys/mman.h>

static volatile int reg __attribute__((aligned(65536)));
static char pad[65536] __attribute__((aligned(65536)));
static volatile int faults;

static void on_fault(int sig)
{
    (void)sig;
    faults++;
    mprotect((void *)&reg, 4096, PROT_READ | PROT_WRITE);
}

static void arm(void)
{
    faults = 0;
    mprotect((void *)&reg, 4096, PROT_NONE);
}

#define CHECK(name, ...) do { arm(); __VA_ARGS__; printf("%s %d\n", name, faults); } while (0)

static int comma(void) { return reg, 7; }

int main(void)
{
    int i, unused = 3;
    pad[0] = 1;
    signal(SIGSEGV, on_fault);
    CHECK("plain", reg);
    CHECK("void", (void)reg);
    CHECK("comma left", (reg, i = 1));
    CHECK("comma right", (i = 1, reg));
    CHECK("list", i = 1, reg);
    CHECK("for init", for (reg; i < 1; i++));
    CHECK("for step", for (i = 0; i < 1; i++, reg));
    CHECK("while", while (reg, i < 1) i++);
    CHECK("return", i = comma());
    CHECK("if", if (reg, 0) i++);
    CHECK("negated", !reg);
    CHECK("compared", (void)(reg == 1));
    CHECK("sizeof", (void)sizeof(reg));
    CHECK("address", (void)&reg);
    CHECK("cast", (int)reg);
    CHECK("value", i = ({ reg; }));
    reg = 41;
    CHECK("value used", i = ({ i = 1; reg; }) + 1);
    printf("%d %d\n", i, ({ int k = 2; k, reg; }));
    printf("%d\n", (int)sizeof(({ (char)1, reg; })));
    printf("%d", ({ i = 3, i + 1; }));
    printf(" %d %d\n", ({ i++, i++; }), 0);
    printf("%d %d\n", ({ "ab", 3; }), (int)(({ 1.5, 2.5; }) * 2));
    (void)unused;
    return 0;
}
