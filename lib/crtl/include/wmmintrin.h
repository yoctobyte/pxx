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
#define _mm_clmulepi64_si128(a, b, n) __PXX_SSE4_IMM2(__m128i, "pclmulqdq", a, b, n)

#endif
