#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main (void) { const char *t[] = { "1e23", "1.7976931348623157e308", "2.2250738585072014e-308", "4.9e-324", "123456789012345678901234567890", "8.98846567431158e307", "9007199254740993", "0.1", "6.02214076e23", "3.14159265358979323846264338327950288", "1e-320", "1e-400", "1e400" };
 for (int i = 0; i < 13; i++) { double d = strtod (t[i], 0); unsigned long long u; memcpy (&u, &d, 8); float f = strtof (t[i], 0); unsigned v; memcpy (&v, &f, 4); printf ("%s %llx %x\n", t[i], u, v); } return 0; }
