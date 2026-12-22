/* `c ? 0 : "s"` and `c ? NULL : p` are pointers (C11 6.5.15p6, a null pointer
   constant against a pointer), not ints. pxx typed them as the int arm, so
   the value went through a 32-bit temp, which a PIE's addresses above 4 GiB
   do not survive (gcc 4.7.4's read-rtl.c, built by pxx, crashed in genpreds). */
#include <stdio.h>
#include <stddef.h>
union u { int i; const char *s; };
struct r { int code; union u fld[2]; };
static const char tail[] = "tail";
int main(int argc, char **argv)
{
    struct r x;
    int c = argc > 5;
    const char *p = c ? NULL : "a";
    const char *q = c ? 0 : tail;
    x.fld[1].s = (c ? NULL : "");
    printf("%d %d %d\n", (int)sizeof(c ? 0 : "a"), (int)sizeof(c ? tail : 0), (int)sizeof(c ? 0 : 1L));
    printf("%s %s [%s] %d\n", p, q, x.fld[1].s, (c ? "x" : 0) == NULL);
    printf("%d\n", (unsigned long)p == (unsigned long)(const char *)"a" || p[0] == 'a');
    return 0;
}
