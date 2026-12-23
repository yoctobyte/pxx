/* SPDX-License-Identifier: Zlib */
/* <wmmintrin.h>: AES-NI and the carry-less multiply, written for pxx from the
   Intel Intrinsics Guide; same shape as <smmintrin.h>.
   feature-c-float16-complex-in-gccs-immintrin */
#ifndef PXX_CRTL_WMMINTRIN_H
#define PXX_CRTL_WMMINTRIN_H 1

#include <smmintrin.h>

__PXX_SSE2_BIN(_mm_aesenc_si128, "aesenc")
__PXX_SSE2_BIN(_mm_aesenclast_si128, "aesenclast")
__PXX_SSE2_BIN(_mm_aesdec_si128, "aesdec")
__PXX_SSE2_BIN(_mm_aesdeclast_si128, "aesdeclast")
__PXX_SSE4_UN(_mm_aesimc_si128, "aesimc")
#define _mm_aeskeygenassist_si128(a, n) __PXX_SSE4_IMM1(__m128i, "aeskeygenassist", a, n)
/* the instruction when n is a constant (as in <smmintrin.h>) */
static __inline__ __m128i _mm_clmulepi64_si128(__m128i __a, __m128i __b, int __n)
{
    unsigned long long __x = __PXX_UQ(__a)[__n & 1], __y = __PXX_UQ(__b)[(__n >> 4) & 1], __lo = 0, __hi = 0;
    int __i;
    for (__i = 0; __i < 64; __i++)
        if (__y >> __i & 1) { __lo ^= __x << __i; if (__i) __hi ^= __x >> (64 - __i); }
    return _mm_set_epi64x(__hi, __lo);
}

#endif
