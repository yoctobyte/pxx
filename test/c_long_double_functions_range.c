/* bug-c-long-double-math-went-through-double: a long double's whole range, and
   the functions as values */
#include <stdio.h>
#include <math.h>
volatile long double big = 0x1p12000L, sm = 0x1p-12000L, x = 10000.5L, s = 0x1p-40L;
typedef long double (*F)(long double);
#define P(e) printf("%-16s %.14Le\n", #e, (long double)(e))
int main(void) { P(__builtin_expl(x)); P(__builtin_fmaxl(x,2)); P(__builtin_tgammal(1000.5L));  P(expl(x)); P(exp2l(x)); P(expm1l(x)); P(expm1l(s)); P(expl(-x)); P(logl(big)); P(logl(sm)); P(log2l(big)); P(log10l(big)); P(log1pl(big)); P(log1pl(s)); P(powl(10, 4000)); P(powl(big, -1)); P(powl(2, 0.5L)); P(sinhl(x)); P(coshl(x)); P(tanhl(x)); P(asinhl(big)); P(acoshl(big)); P(atanl(big)); P(tgammal(1000.5L)); P(lgammal(big)); P(erfl(0.5L)); P(erfcl(100.0L)); P(sinl(x)); P(sinl(sm)); P(tanl(sm)); P(asinl(sm)); P(atanl(sm)); P(sinhl(sm)); P(erfl(sm)); P(atanhl(sm)); P(cosl(x)); P(acosl(0.3L));  F f = fabsl, g[] = { rintl, cbrtl, tgammal }; P(f(-x)); P(g[0](2.5L)); P(g[1](big)); P(g[2](5)); P(sinl(0x1p12000L)); P(cosl(1e4000L)); P(tanl(-1e300L)); P(lgammal(-1e15L - 0.5L)); P(tgammal(-1000.5L)); return 0; }
