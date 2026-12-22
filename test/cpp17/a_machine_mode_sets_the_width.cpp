// __attribute__ ((mode (X))), as gcc's wide-int.cc uses it: it was ignored,
// so UDItype was 4 bytes
#include <stdio.h>
typedef unsigned int UQ __attribute__ ((mode (QI)));
typedef int SI __attribute__ ((mode (SI)));
typedef unsigned int UW __attribute__ ((mode (DI)));
typedef int DI __attribute__ ((__mode__ (__DI__)));
typedef unsigned int HI __attribute__ ((mode (HI)));
typedef int W __attribute__ ((__mode__ (__word__)));
typedef int P __attribute__ ((__mode__ (__pointer__)));
struct s { unsigned int a __attribute__ ((mode (DI))); char c; };
int main (void) { UW x = 1; x <<= 40; printf ("%d %d %d %d %d %d %d %d %lu\n", (int) sizeof (UQ), (int) sizeof (SI), (int) sizeof (UW), (int) sizeof (DI), (int) sizeof (HI), (int) sizeof (W), (int) sizeof (P), (int) sizeof (struct s), (unsigned long) x); return 0; }
typedef int __attribute__ ((mode (DI))) pre_t;
typedef float XD __attribute__ ((mode (DF)));
struct T2 { unsigned f __attribute__ ((mode (TI))); static_assert (sizeof (pre_t) == 8 && sizeof (XD) == 8, ""); };
static_assert (sizeof (T2) == 16, "");
