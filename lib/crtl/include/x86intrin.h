/* SPDX-License-Identifier: Zlib */
/* <x86intrin.h>: <immintrin.h> and the time stamp counter.
   feature-c-float16-complex-in-gccs-immintrin */
#ifndef PXX_CRTL_X86INTRIN_H
#define PXX_CRTL_X86INTRIN_H 1

#include <immintrin.h>

static __inline__ unsigned long long __rdtsc(void)
{
    unsigned int __lo, __hi;
    __asm__ __volatile__("rdtsc" : "=a"(__lo), "=d"(__hi));
    return ((unsigned long long)__hi << 32) | __lo;
}
static __inline__ unsigned long long __rdtscp(unsigned int *__aux)
{
    unsigned int __lo, __hi, __c;
    __asm__ __volatile__("rdtscp" : "=a"(__lo), "=d"(__hi), "=c"(__c));
    *__aux = __c;
    return ((unsigned long long)__hi << 32) | __lo;
}

#endif
