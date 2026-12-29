/* -fcf-protection=branch: every function starts with endbr64 (endbr32 on
   i386), and the program works the same: calls through pointers, a
   variadic function, setjmp, a callback from the C library and a body
   whose over-aligned local takes the entry stub. The last field counts
   the functions of this file whose first bytes are the mark. */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <setjmp.h>
#include <string.h>

static int twice(int x) { return 2 * x; }
int thrice(int x) { return 3 * x; }
static int (*ops[2])(int) = { twice, thrice };

static int sum(int n, ...)
{
    va_list ap; int s = 0;
    va_start(ap, n);
    while (n-- > 0) s += va_arg(ap, int);
    va_end(ap);
    return s;
}

static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

static int aligned_local(void)
{
    _Alignas(64) char buf[64];
    memset(buf, 7, sizeof buf);
    return buf[63] + (int)((unsigned long)buf % 64);
}

static jmp_buf jb;
static void jump_back(void) { longjmp(jb, 4); }

static int marked(const void *f)
{
    const unsigned char *p = f;
#if defined(__i386__)
    return p[0] == 0xf3 && p[1] == 0x0f && p[2] == 0x1e && p[3] == 0xfb;
#else
    return p[0] == 0xf3 && p[1] == 0x0f && p[2] == 0x1e && p[3] == 0xfa;
#endif
}

int main(void)
{
    int v[5] = { 5, 1, 4, 2, 3 }, r, i, n = 0;
    qsort(v, 5, sizeof v[0], cmp);
    r = setjmp(jb);
    if (r == 0) jump_back();
    printf("%d %d %d %d%d%d%d%d %d %d", ops[0](10), ops[1](10), sum(3, 4, 5, 6),
           v[0], v[1], v[2], v[3], v[4], aligned_local(), r);
    {
        const void *fs[] = { (const void *)twice, (const void *)thrice, (const void *)sum,
                             (const void *)cmp, (const void *)aligned_local,
                             (const void *)jump_back, (const void *)marked, (const void *)main };
        for (i = 0; i < 8; i++) n += marked(fs[i]);
    }
    printf(" %d\n", n);
    return 0;
}
