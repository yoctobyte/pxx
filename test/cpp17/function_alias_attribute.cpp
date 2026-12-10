// A function declared with __attribute__((alias("t"))) is defined here as
// another name for t (gcc ggc-page.cc: ggc_internal_alloc and
// ggc_internal_alloc_no_dtor alias the extern "C" ggc_internal_alloc_). The
// frontend dropped the attribute and every caller was left undefined.
#include <stdio.h>
void *grab (unsigned long n, int tag);
void *grab_no_dtor (unsigned long n, int tag);
static char pool[64];
extern "C" void *grab_ (unsigned long n, int tag) { return pool + n + tag; }
extern void *grab (unsigned long n, int tag) __attribute__((__alias__ ("grab_")));
extern void *grab_no_dtor (unsigned long n, int tag) __attribute__((alias ("grab_")));
int main () { printf ("%d %d\n", (int) ((char *) grab (3, 1) - pool), (int) ((char *) grab_no_dtor (5, 2) - pool)); return 0; }
