/* b++ and --b of a _Bool local set to one constant */
#include <stdio.h>
int main(void) { _Bool b = 1; b++; _Bool c = 0; --c; _Bool d = 1; int k = d--; _Bool e = 0; ++e; printf("%d %d %d %d %d\n", b, c, d, k, e); return 0; }
