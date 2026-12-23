/* C99 fenv exception flags on x86-64: MXCSR's sticky bits, as glibc reports
   them (libgcc's libbid needs FE_INEXACT and friends).
   feature-nodisx-gcc-4-7-4-built-by-pxx */
#include <fenv.h>
#include <stdio.h>
int main(void)
{
    volatile double z = 0.0, one = 1.0, big = 1e308, r;
    fexcept_t saved;
    feclearexcept(FE_ALL_EXCEPT);
    printf("clear: %d\n", fetestexcept(FE_ALL_EXCEPT) != 0);
    r = one / z;
    printf("div by zero: %d %d\n", fetestexcept(FE_DIVBYZERO) != 0, fetestexcept(FE_OVERFLOW) != 0);
    feclearexcept(FE_DIVBYZERO);
    r = big * big;
    printf("overflow: %d inexact: %d zero: %d\n", fetestexcept(FE_OVERFLOW) != 0, fetestexcept(FE_INEXACT) != 0, fetestexcept(FE_DIVBYZERO) != 0);
    fegetexceptflag(&saved, FE_OVERFLOW);
    feclearexcept(FE_ALL_EXCEPT);
    fesetexceptflag(&saved, FE_OVERFLOW);
    printf("restored overflow: %d\n", fetestexcept(FE_OVERFLOW) != 0);
    feclearexcept(FE_ALL_EXCEPT);
    feraiseexcept(FE_INVALID | FE_UNDERFLOW);
    printf("raised: %d %d %d\n", fetestexcept(FE_INVALID) != 0, fetestexcept(FE_UNDERFLOW) != 0, fetestexcept(FE_INEXACT) != 0);
    (void)r;
    return 0;
}
