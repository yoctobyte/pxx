#include <stdio.h>
#include <stddef.h>
#include <string.h>
struct r { const wchar_t *p; int k; };
const wchar_t *f (int i) { return i ? L"first literal" : L"second"; }
struct r g (void) { struct r x = { L"in struct", 1 }; return x; }
static void w (const wchar_t *p) { for (; *p; p++) putchar ((int) *p); putchar (' '); }
int clobber (void) { char b[2000]; memset (b, 'x', sizeof b); return b[5]; }
struct r tab[] = { { L"table one", 1 }, { L"two", 2 } };
int main (void)
{
  const wchar_t *a = f (0), *b = f (1); struct r x = g (); clobber (); w (a); w (b); w (x.p); w (tab[0].p); w (tab[1].p);
  printf ("%d\n", f (1) == f (1)); return 0;
}
