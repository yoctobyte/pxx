/* Two default --emit-obj objects linked together share ONE copy of crtl's
   file-scope state: srand in one seeds rand in the other, strtok(NULL)
   continues another object's scan, an atexit handler registered in one runs,
   and a locale set with uselocale in one is what wcwidth sees in the other.
   bug-a-default-emit-obj-objects-each-keep-private-crtl-state; gcc is the
   oracle. The other half is test/fixtures/crtl_state_other.c. */
#define _XOPEN_SOURCE 700
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
void seed(void);
char *tok1(char *);
int width_of(wchar_t c);

int main(void)
{
    char buf[] = "a,b,c";
    int r1, r2;
    char *t1, *t2;
    locale_t l;
    seed();
    r1 = rand();
    srand(12345);
    r2 = rand();
    printf("rand after srand in other unit matches: %d\n", r1 == r2);
    t1 = tok1(buf);
    t2 = strtok(NULL, ",");
    printf("strtok continues across units: %s %s\n", t1, t2 ? t2 : "(null)");
    l = newlocale(LC_CTYPE_MASK, "C.UTF-8", (locale_t)0);
    if (l) uselocale(l);
    printf("wcwidth(U+4E00) in other unit: %d\n", width_of(0x4E00));
    return 0;
}
