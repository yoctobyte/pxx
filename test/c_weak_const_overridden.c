#include <stdio.h>
struct m { long double ld; int k; }; 
__attribute__((weak)) const struct m shared = { 2.5L, 7 };
__attribute__((weak)) const long double plain = 1.25L;
int main (void) { const struct m *volatile p = &shared; const long double *volatile q = &plain; printf ("%d %d %d\n", (int) (p->ld * 2), p->k, (int) (*q * 4)); return 0; }
