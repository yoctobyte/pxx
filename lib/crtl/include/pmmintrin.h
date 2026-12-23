/* SPDX-License-Identifier: Zlib */
/* <pmmintrin.h>: SSE3. Nothing integer code needs beyond SSE2, so this only
   chains the headers the way the hardware levels chain.
   feature-c-x86-simd-intrinsics-for-pixman */
#ifndef PXX_CRTL_PMMINTRIN_H
#define PXX_CRTL_PMMINTRIN_H 1

#include <emmintrin.h>

__PXX_SSE_BIN(__m128, _mm_hadd_ps, "haddps")
__PXX_SSE_BIN(__m128, _mm_hsub_ps, "hsubps")
__PXX_SSE_BIN(__m128, _mm_addsub_ps, "addsubps")
__PXX_SSE_BIN(__m128d, _mm_hadd_pd, "haddpd")
__PXX_SSE_BIN(__m128d, _mm_hsub_pd, "hsubpd")
__PXX_SSE_BIN(__m128d, _mm_addsub_pd, "addsubpd")
__PXX_SSE_UN(__m128, _mm_movehdup_ps, __m128, "movshdup")
__PXX_SSE_UN(__m128, _mm_moveldup_ps, __m128, "movsldup")
__PXX_SSE_UN(__m128d, _mm_movedup_pd, __m128d, "movddup")
#define _mm_loaddup_pd _mm_load1_pd
#define _mm_lddqu_si128 _mm_loadu_si128
#define _MM_DENORMALS_ZERO_MASK 0x0040
#define _MM_DENORMALS_ZERO_ON 0x0040
#define _MM_DENORMALS_ZERO_OFF 0x0000
#define _MM_GET_DENORMALS_ZERO_MODE() (_mm_getcsr() & _MM_DENORMALS_ZERO_MASK)
#define _MM_SET_DENORMALS_ZERO_MODE(v) _mm_setcsr((_mm_getcsr() & ~_MM_DENORMALS_ZERO_MASK) | (v))

#endif
