/* (unsigned __int128) of a 64-bit unsigned constant zero-extends: the C
   constant folder folded the cast's widening `x + 0` into a constant typed
   128-bit, and codegen sign-extended it (fmt format-test format_dec) */
#include <stdio.h>
#define H(x) printf ("%lx ", (unsigned long) ((x) >> 64))
int main (void) { printf ("%d %d ", 18446744073709551615UL > 0, (unsigned long) -1 > 0); H ((unsigned __int128) (18446744073709551615UL + 0)); H ((unsigned __int128) (unsigned long) 18446744073709551615UL); unsigned long m = 18446744073709551615UL; H ((unsigned __int128) m); H ((unsigned __int128) 0x8000000000000000UL); H ((__int128) 5UL); printf ("\n"); return 0; }
