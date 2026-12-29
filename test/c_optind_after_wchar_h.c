/* an extern of a header read by the late part of crtl first */
/* `extern int optind;` of a header the crtl's own sources read first is not a
   declaration that comes after main. */
#include <wchar.h>
#include <wctype.h>
#include <unistd.h>
#include <stdio.h>

int main(void)
{
    char *av[] = { "p", "-a", "-b", "x", "y", 0 };
    wchar_t w[20];
    int c, n = 0;
    optind = 1; opterr = 0;
    while ((c = getopt(5, av, "ab:")) != -1) n = n * 10 + (c - 'a' + 1);
    swprintf(w, 20, L"%d", n);
    printf("%d %d %ls %d\n", n, optind, w, iswalpha(L'a') != 0);
    return 0;
}
