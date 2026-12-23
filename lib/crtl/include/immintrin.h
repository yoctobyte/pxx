/* SPDX-License-Identifier: Zlib */
/* <immintrin.h>: every x86 intrinsic pxx has: SSE through SSE4.2, AES-NI,
   PCLMULQDQ, SHA, popcnt, rdrand and rdseed. There is no AVX: __m256i and the
   _mm256_ names are undeclared, and __AVX__ is not defined, so code that
   tests for it takes its other path. gcc's own header cannot stand in: it
   needs gcc's __builtin_ia32_ functions and _Float16.
   feature-c-float16-complex-in-gccs-immintrin */
#ifndef PXX_CRTL_IMMINTRIN_H
#define PXX_CRTL_IMMINTRIN_H 1

#include <mmintrin.h>
#include <xmmintrin.h>
#include <emmintrin.h>
#include <pmmintrin.h>
#include <tmmintrin.h>
#include <smmintrin.h>
#include <wmmintrin.h>

__PXX_SSE2_BIN(_mm_sha256msg1_epu32, "sha256msg1")
__PXX_SSE2_BIN(_mm_sha256msg2_epu32, "sha256msg2")
static __inline__ __m128i _mm_sha256rnds2_epu32(__m128i __a, __m128i __b, __m128i __k)
{
    __m128i __r;
    __asm__("movdqu %3, %%xmm0\n\tmovdqu %1, %%xmm1\n\tmovdqu %2, %%xmm2\n\tsha256rnds2 %%xmm2, %%xmm1\n\tmovdqu %%xmm1, %0"
            : "=m"(__r) : "m"(__a), "m"(__b), "m"(__k) : "xmm0", "xmm1", "xmm2");
    return __r;
}

/* 1 when the processor had a random number ready */
#define __PXX_RANDOM(name, T, insn) \
static __inline__ int name(T *__p) \
{ \
    T __v; unsigned char __ok; \
    __asm__ __volatile__(insn " %0\n\tsetc %1" : "=r"(__v), "=q"(__ok) : : "cc"); \
    *__p = __v; \
    return __ok; \
}
__PXX_RANDOM(_rdrand32_step, unsigned int, "rdrand")
__PXX_RANDOM(_rdrand64_step, unsigned long long, "rdrand")
__PXX_RANDOM(_rdseed32_step, unsigned int, "rdseed")
__PXX_RANDOM(_rdseed64_step, unsigned long long, "rdseed")

#endif
