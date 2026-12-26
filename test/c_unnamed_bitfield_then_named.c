/* An unnamed bit-field followed by named ones in one declaration:
   Linux cpuid/types.h has u32 : 31, invalid : 1; and the names after the
   unnamed one were never declared. Compared with gcc.
   goal-compile-linux-tinyconfig */
#include <stdio.h>
struct r { unsigned : 31, invalid : 1; };
struct s { unsigned a : 3, : 5, b : 4; unsigned short : 0; char c; };
int main(void){ union { struct r r; unsigned v; } u; struct s x = {0}; u.v = 0x80000000u; x.a = 5; x.b = 9; x.c = 7; printf("%d %d %d %d %d %d\n", u.r.invalid, (int)sizeof(struct r), x.a, x.b, x.c, (int)sizeof(struct s)); return 0; }
