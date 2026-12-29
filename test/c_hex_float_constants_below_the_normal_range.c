/* 0x1p-1060 and its neighbours */
#include <stdio.h>
double t[] = { 0x1p-1060, 0x1.8p-1070, 0x1p-1074, 0x1p-1075, 0x1.8p-1075, 0x1p-1076, 0x1.fffffffffffffp-1023, 0x1p-1022, 0x0.0000000000001p-1022 };
int main(void) { for (int i = 0; i < sizeof t / sizeof *t; i++) printf("%a %g\n", t[i], t[i]); return 0; }
