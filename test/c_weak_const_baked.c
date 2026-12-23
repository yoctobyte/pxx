#include <complex.h>
typedef struct { int a; double d; } P; enum e { E1 = 5 };
#define W __attribute__((weak)) const
#include <stdio.h>
W double c01 = 1.0 / 3; W double c02[] = { 1.0 / 3, -(2.0), 2 * 3.5 + 1, (double) 7, 1e300 * 10 }; W float c03[] = { 1.0f / 3, (float) 0.1, 7 };
W struct { double d; float f; } c04 = { 1.0 / 7, 2.5 * 2 }; W P c05 = (P) { 1, 2.0 }; W P c06[2] = { { 1, 0.5 }, (P) { 2, 1.5 } };
W long double c07 = 1.5L; W struct { long double l; } c08 = { 0.25L }; W long double c09[2] = { -1, 2.0L };
W __int128 c10 = 5; W struct { __int128 q; } c11 = { -5 }; W _Bool c12[2] = { 5, 0 }; W double c13[2] = { __builtin_inf (), -__builtin_nan ("") };
W struct { unsigned a:3, b:7; long long c:50; } c14 = { 1, 2, -3 }; W struct { enum e e; char s[5]; const char *p; } c15 = { E1, "abc", "xyz" + 1 };
W union { double d; long l; } c16 = { 1.25 }; W union { long l; double d; } c17 = { .d = 2.5 }; W int c18 = sizeof (P) * 3 + (E1 == 5 ? 7 : 9);
W double _Complex c19 = 1.0; W long c20[3] = { [1] = (long) 3.9, ~0L }; W double c21 = (int) 3.7 + 0.5; W double c22 = 1 ? 2.5 : 3.5; W float c23 = -1.5f; W double c24[2] = { +1.5, - -2.5 };
static void d (const char *n, const void *p, int z) { const unsigned char *b = p; int i; printf ("%s ", n); for (i = 0; i < z; i++) printf ("%02x", b[i]); printf ("\n"); }
#define D(x) d (#x, &x, sizeof x)
int main (void) { D (c01); D (c02); D (c03); D (c04); D (c05); D (c06); d ("c07", &c07, 10); d ("c08", &c08, 10); d ("c09", &c09[0], 10); d ("c09b", &c09[1], 10); D (c10); D (c11); D (c12); D (c13); D (c14); d ("c15", &c15, 9); printf ("%s\n", c15.p); D (c16); D (c17); D (c18); D (c19); D (c20); D (c21); D (c22); D (c23); D (c24); return 0; }
