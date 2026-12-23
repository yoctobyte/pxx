/* SPDX-License-Identifier: Zlib */
/* <tmmintrin.h>: the SSSE3 integer intrinsics, written for pxx from the Intel
   Intrinsics Guide; same layout and shape as <emmintrin.h>.
   feature-c-x86-simd-intrinsics-for-pixman */
#ifndef PXX_CRTL_TMMINTRIN_H
#define PXX_CRTL_TMMINTRIN_H 1

#include <pmmintrin.h>

__PXX_SSE2_BIN(_mm_shuffle_epi8, "pshufb")
__PXX_SSE2_BIN(_mm_maddubs_epi16, "pmaddubsw")
__PXX_SSE2_BIN(_mm_mulhrs_epi16, "pmulhrsw")
__PXX_SSE2_BIN(_mm_hadd_epi16, "phaddw")
__PXX_SSE2_BIN(_mm_hadd_epi32, "phaddd")
__PXX_SSE2_BIN(_mm_hadds_epi16, "phaddsw")
__PXX_SSE2_BIN(_mm_hsub_epi16, "phsubw")
__PXX_SSE2_BIN(_mm_hsub_epi32, "phsubd")
__PXX_SSE2_BIN(_mm_hsubs_epi16, "phsubsw")
__PXX_SSE2_BIN(_mm_sign_epi8, "psignb")
__PXX_SSE2_BIN(_mm_sign_epi16, "psignw")
__PXX_SSE2_BIN(_mm_sign_epi32, "psignd")

#define __PXX_SSSE3_UN(name, insn) \
static __inline__ __m128i name(__m128i __a) \
{ \
    __m128i __r; \
    __asm__("movdqu %1, %%xmm0\n\t" insn " %%xmm0, %%xmm0\n\tmovdqu %%xmm0, %0" \
            : "=m"(__r) : "m"(__a) : "xmm0"); \
    return __r; \
}
__PXX_SSSE3_UN(_mm_abs_epi8, "pabsb")
__PXX_SSSE3_UN(_mm_abs_epi16, "pabsw")
__PXX_SSSE3_UN(_mm_abs_epi32, "pabsd")

/* palignr by an immediate: bytes n..n+15 of the 32-byte a:b (b low) */
static __inline__ __m128i _mm_alignr_epi8(__m128i __a, __m128i __b, int __n)
{
    __m128i __r; int __i, __k;
    for (__i = 0; __i < 16; __i++) {
        __k = __i + __n;
        __PXX_UB(__r)[__i] = __k < 16 ? __PXX_UB(__b)[__k] : (__k < 32 ? __PXX_UB(__a)[__k - 16] : 0);
    }
    return __r;
}

#endif
