/* SPDX-License-Identifier: Zlib */
/* <popcntintrin.h>: the popcnt instruction, written for pxx.
   feature-c-float16-complex-in-gccs-immintrin */
#ifndef PXX_CRTL_POPCNTINTRIN_H
#define PXX_CRTL_POPCNTINTRIN_H 1

static __inline__ int _mm_popcnt_u32(unsigned int __v)
{
    int __r;
    __asm__("popcntl %1, %0" : "=r"(__r) : "m"(__v) : "cc");
    return __r;
}
static __inline__ long long _mm_popcnt_u64(unsigned long long __v)
{
    long long __r;
    __asm__("popcntq %1, %0" : "=r"(__r) : "m"(__v) : "cc");
    return __r;
}

#endif
