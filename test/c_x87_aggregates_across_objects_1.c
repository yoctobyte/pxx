/* long double and _Complex long double, alone and in structs and unions, by
   value between a pxx and a gcc object, in both directions (SysV: memory as
   arguments, st0 and st1 as results). */
#include "c_x87_aggregates.h"
DEF (p, g)
#ifdef SOLO
DEF (g, p)
#endif
int main (void) { prun (); grun (); return 0; }
