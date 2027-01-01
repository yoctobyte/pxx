#include <stdio.h>
int g1, (*g2) = &g1, (g3) = 4;
int main(void) { int c = 3, (*b) = &c, (d) = 5, *(e) = &d, (f)[2] = { 7, 8 }; *b += *e; g1 = 2; printf("%d %d %d %d %d\n", c, d, f[1], *g2, g3); return 0; }
