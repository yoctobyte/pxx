/* SPDX-License-Identifier: Zlib */
/* <smmintrin.h>: SSE4.1 (and SSE4.2, which gcc's header brings too), written
   for pxx from the Intel Intrinsics Guide; same layout and shape as
   <emmintrin.h>. The processor must have the instructions: check with cpuid,
   as with any compiler.
   feature-c-float16-complex-in-gccs-immintrin */
#ifndef PXX_CRTL_SMMINTRIN_H
#define PXX_CRTL_SMMINTRIN_H 1

#include <tmmintrin.h>

/* r = OP a, one instruction, xmm0 to xmm0 */
#define __PXX_SSE4_UN(name, insn) \
static __inline__ __m128i name(__m128i __a) \
{ \
    __m128i __r; \
    __asm__("movdqu %1, %%xmm0\n\t" insn " %%xmm0, %%xmm0\n\tmovdqu %%xmm0, %0" \
            : "=m"(__r) : "m"(__a) : "xmm0"); \
    return __r; \
}

/* An instruction whose last operand is an immediate is a macro over a
   statement expression, so the constant reaches the instruction. */
#define __PXX_SSE4_IMM2(T, insn, a, b, n) \
    (__extension__ ({ \
        T __pxx_a = (a), __pxx_b = (b), __pxx_r; \
        __asm__("movdqu %1, %%xmm0\n\tmovdqu %2, %%xmm1\n\t" insn " %3, %%xmm1, %%xmm0\n\tmovdqu %%xmm0, %0" \
                : "=m"(__pxx_r) : "m"(__pxx_a), "m"(__pxx_b), "i"(n) : "xmm0", "xmm1"); \
        __pxx_r; }))
#define __PXX_SSE4_IMM1(T, insn, a, n) \
    (__extension__ ({ \
        T __pxx_a = (a), __pxx_r; \
        __asm__("movdqu %1, %%xmm0\n\t" insn " %2, %%xmm0, %%xmm0\n\tmovdqu %%xmm0, %0" \
                : "=m"(__pxx_r) : "m"(__pxx_a), "i"(n) : "xmm0"); \
        __pxx_r; }))

__PXX_SSE2_BIN(_mm_mullo_epi32, "pmulld")
__PXX_SSE2_BIN(_mm_mul_epi32, "pmuldq")
__PXX_SSE2_BIN(_mm_cmpeq_epi64, "pcmpeqq")
__PXX_SSE2_BIN(_mm_packus_epi32, "packusdw")
__PXX_SSE2_BIN(_mm_min_epi8, "pminsb")
__PXX_SSE2_BIN(_mm_max_epi8, "pmaxsb")
__PXX_SSE2_BIN(_mm_min_epu16, "pminuw")
__PXX_SSE2_BIN(_mm_max_epu16, "pmaxuw")
__PXX_SSE2_BIN(_mm_min_epi32, "pminsd")
__PXX_SSE2_BIN(_mm_max_epi32, "pmaxsd")
__PXX_SSE2_BIN(_mm_min_epu32, "pminud")
__PXX_SSE2_BIN(_mm_max_epu32, "pmaxud")
__PXX_SSE4_UN(_mm_minpos_epu16, "phminposuw")

__PXX_SSE4_UN(_mm_cvtepi8_epi16, "pmovsxbw")
__PXX_SSE4_UN(_mm_cvtepi8_epi32, "pmovsxbd")
__PXX_SSE4_UN(_mm_cvtepi8_epi64, "pmovsxbq")
__PXX_SSE4_UN(_mm_cvtepi16_epi32, "pmovsxwd")
__PXX_SSE4_UN(_mm_cvtepi16_epi64, "pmovsxwq")
__PXX_SSE4_UN(_mm_cvtepi32_epi64, "pmovsxdq")
__PXX_SSE4_UN(_mm_cvtepu8_epi16, "pmovzxbw")
__PXX_SSE4_UN(_mm_cvtepu8_epi32, "pmovzxbd")
__PXX_SSE4_UN(_mm_cvtepu8_epi64, "pmovzxbq")
__PXX_SSE4_UN(_mm_cvtepu16_epi32, "pmovzxwd")
__PXX_SSE4_UN(_mm_cvtepu16_epi64, "pmovzxwq")
__PXX_SSE4_UN(_mm_cvtepu32_epi64, "pmovzxdq")

/* the lane of b where the top bit of the mask's lane is set, else a's */
#define __PXX_SSE4_BLENDV(T, name, insn) \
static __inline__ T name(T __a, T __b, T __m) \
{ \
    T __r; \
    __asm__("movdqu %3, %%xmm0\n\tmovdqu %1, %%xmm1\n\tmovdqu %2, %%xmm2\n\t" insn " %%xmm2, %%xmm1\n\tmovdqu %%xmm1, %0" \
            : "=m"(__r) : "m"(__a), "m"(__b), "m"(__m) : "xmm0", "xmm1", "xmm2"); \
    return __r; \
}
__PXX_SSE4_BLENDV(__m128i, _mm_blendv_epi8, "pblendvb")
__PXX_SSE4_BLENDV(__m128, _mm_blendv_ps, "blendvps")
__PXX_SSE4_BLENDV(__m128d, _mm_blendv_pd, "blendvpd")

/* by an immediate: with a constant one (the only kind gcc takes) a call is the
   instruction itself, as for the other single-instruction intrinsics */
static __inline__ __m128i _mm_blend_epi16(__m128i __a, __m128i __b, int __n)
{
    int __i;
    for (__i = 0; __i < 8; __i++) if (__n >> __i & 1) __PXX_W(__a)[__i] = __PXX_W(__b)[__i];
    return __a;
}
static __inline__ __m128 _mm_blend_ps(__m128 __a, __m128 __b, int __n)
{
    int __i;
    for (__i = 0; __i < 4; __i++) if (__n >> __i & 1) __PXX_D(__a)[__i] = __PXX_D(__b)[__i];
    return __a;
}
static __inline__ __m128d _mm_blend_pd(__m128d __a, __m128d __b, int __n)
{
    int __i;
    for (__i = 0; __i < 2; __i++) if (__n >> __i & 1) __PXX_Q(__a)[__i] = __PXX_Q(__b)[__i];
    return __a;
}
#define _mm_mpsadbw_epu8(a, b, n) __PXX_SSE4_IMM2(__m128i, "mpsadbw", a, b, n)
#define _mm_dp_ps(a, b, n)       __PXX_SSE4_IMM2(__m128, "dpps", a, b, n)
#define _mm_dp_pd(a, b, n)       __PXX_SSE4_IMM2(__m128d, "dppd", a, b, n)
#define _mm_insert_ps(a, b, n)   __PXX_SSE4_IMM2(__m128, "insertps", a, b, n)

#define _MM_FROUND_TO_NEAREST_INT 0
#define _MM_FROUND_TO_NEG_INF 1
#define _MM_FROUND_TO_POS_INF 2
#define _MM_FROUND_TO_ZERO 3
#define _MM_FROUND_CUR_DIRECTION 4
#define _MM_FROUND_RAISE_EXC 0
#define _MM_FROUND_NO_EXC 8
#define _MM_FROUND_NINT  (_MM_FROUND_TO_NEAREST_INT | _MM_FROUND_RAISE_EXC)
#define _MM_FROUND_FLOOR (_MM_FROUND_TO_NEG_INF | _MM_FROUND_RAISE_EXC)
#define _MM_FROUND_CEIL  (_MM_FROUND_TO_POS_INF | _MM_FROUND_RAISE_EXC)
#define _MM_FROUND_TRUNC (_MM_FROUND_TO_ZERO | _MM_FROUND_RAISE_EXC)
#define _MM_FROUND_RINT  (_MM_FROUND_CUR_DIRECTION | _MM_FROUND_RAISE_EXC)
#define _MM_FROUND_NEARBYINT (_MM_FROUND_CUR_DIRECTION | _MM_FROUND_NO_EXC)

#define __PXX_SSE4_ROUND(call) \
    switch (__n & 7) { \
    case 0: return call(0); case 1: return call(1); case 2: return call(2); case 3: return call(3); \
    default: return call(4); }
#define __PXX_RPS(n) __PXX_SSE4_IMM1(__m128, "roundps", __a, n)
#define __PXX_RPD(n) __PXX_SSE4_IMM1(__m128d, "roundpd", __a, n)
#define __PXX_RSS(n) __PXX_SSE4_IMM2(__m128, "roundss", __a, __b, n)
#define __PXX_RSD(n) __PXX_SSE4_IMM2(__m128d, "roundsd", __a, __b, n)
static __inline__ __m128 _mm_round_ps(__m128 __a, int __n) { __PXX_SSE4_ROUND(__PXX_RPS) }
static __inline__ __m128d _mm_round_pd(__m128d __a, int __n) { __PXX_SSE4_ROUND(__PXX_RPD) }
static __inline__ __m128 _mm_round_ss(__m128 __a, __m128 __b, int __n) { __PXX_SSE4_ROUND(__PXX_RSS) }
static __inline__ __m128d _mm_round_sd(__m128d __a, __m128d __b, int __n) { __PXX_SSE4_ROUND(__PXX_RSD) }
#define _mm_floor_ps(a)    _mm_round_ps(a, _MM_FROUND_FLOOR)
#define _mm_floor_pd(a)    _mm_round_pd(a, _MM_FROUND_FLOOR)
#define _mm_floor_ss(a, b) _mm_round_ss(a, b, _MM_FROUND_FLOOR)
#define _mm_floor_sd(a, b) _mm_round_sd(a, b, _MM_FROUND_FLOOR)
#define _mm_ceil_ps(a)     _mm_round_ps(a, _MM_FROUND_CEIL)
#define _mm_ceil_pd(a)     _mm_round_pd(a, _MM_FROUND_CEIL)
#define _mm_ceil_ss(a, b)  _mm_round_ss(a, b, _MM_FROUND_CEIL)
#define _mm_ceil_sd(a, b)  _mm_round_sd(a, b, _MM_FROUND_CEIL)

/* lanes in and out */
static __inline__ int _mm_extract_epi8(__m128i __a, int __i) { return __PXX_UB(__a)[__i & 15]; }
static __inline__ int _mm_extract_epi32(__m128i __a, int __i) { return __PXX_D(__a)[__i & 3]; }
static __inline__ long long _mm_extract_epi64(__m128i __a, int __i) { return __PXX_Q(__a)[__i & 1]; }
static __inline__ int _mm_extract_ps(__m128 __a, int __i) { return __PXX_D(__a)[__i & 3]; }
static __inline__ __m128i _mm_insert_epi8(__m128i __a, int __v, int __i) { __PXX_UB(__a)[__i & 15] = __v; return __a; }
static __inline__ __m128i _mm_insert_epi32(__m128i __a, int __v, int __i) { __PXX_D(__a)[__i & 3] = __v; return __a; }
static __inline__ __m128i _mm_insert_epi64(__m128i __a, long long __v, int __i) { __PXX_Q(__a)[__i & 1] = __v; return __a; }
static __inline__ __m128i _mm_stream_load_si128(void *__p) { return *(__m128i *)__p; }

/* ptest, by its definition */
static __inline__ int _mm_testz_si128(__m128i __a, __m128i __m)
{
    return ((__PXX_Q(__a)[0] & __PXX_Q(__m)[0]) | (__PXX_Q(__a)[1] & __PXX_Q(__m)[1])) == 0;
}
static __inline__ int _mm_testc_si128(__m128i __a, __m128i __m)
{
    return ((~__PXX_Q(__a)[0] & __PXX_Q(__m)[0]) | (~__PXX_Q(__a)[1] & __PXX_Q(__m)[1])) == 0;
}
static __inline__ int _mm_testnzc_si128(__m128i __a, __m128i __m)
{
    return !_mm_testz_si128(__a, __m) && !_mm_testc_si128(__a, __m);
}
#define _mm_test_all_zeros(m, v) _mm_testz_si128((m), (v))
#define _mm_test_mix_ones_zeros(m, v) _mm_testnzc_si128((m), (v))
static __inline__ int _mm_test_all_ones(__m128i __a) { return (__PXX_Q(__a)[0] & __PXX_Q(__a)[1]) == -1; }

/* SSE4.2 */
__PXX_SSE2_BIN(_mm_cmpgt_epi64, "pcmpgtq")

static __inline__ unsigned int _mm_crc32_u8(unsigned int __c, unsigned char __v)
{
    __asm__("crc32b %1, %0" : "+r"(__c) : "m"(__v));
    return __c;
}
static __inline__ unsigned int _mm_crc32_u16(unsigned int __c, unsigned short __v)
{
    __asm__("crc32w %1, %0" : "+r"(__c) : "m"(__v));
    return __c;
}
static __inline__ unsigned int _mm_crc32_u32(unsigned int __c, unsigned int __v)
{
    __asm__("crc32l %1, %0" : "+r"(__c) : "m"(__v));
    return __c;
}
static __inline__ unsigned long long _mm_crc32_u64(unsigned long long __c, unsigned long long __v)
{
    __asm__("crc32q %1, %0" : "+r"(__c) : "m"(__v));
    return __c;
}

/* the string compares: how the bytes or words are read, what is compared,
   and which end of the result counts */
#define _SIDD_UBYTE_OPS 0x00
#define _SIDD_UWORD_OPS 0x01
#define _SIDD_SBYTE_OPS 0x02
#define _SIDD_SWORD_OPS 0x03
#define _SIDD_CMP_EQUAL_ANY 0x00
#define _SIDD_CMP_RANGES 0x04
#define _SIDD_CMP_EQUAL_EACH 0x08
#define _SIDD_CMP_EQUAL_ORDERED 0x0c
#define _SIDD_POSITIVE_POLARITY 0x00
#define _SIDD_NEGATIVE_POLARITY 0x10
#define _SIDD_MASKED_POSITIVE_POLARITY 0x20
#define _SIDD_MASKED_NEGATIVE_POLARITY 0x30
#define _SIDD_LEAST_SIGNIFICANT 0x00
#define _SIDD_MOST_SIGNIFICANT 0x40
#define _SIDD_BIT_MASK 0x00
#define _SIDD_UNIT_MASK 0x40

#define _mm_cmpistri(a, b, n) \
    (__extension__ ({ \
        __m128i __pxx_a = (a), __pxx_b = (b); int __pxx_i; \
        __asm__("movdqu %1, %%xmm0\n\tmovdqu %2, %%xmm1\n\tpcmpistri %3, %%xmm1, %%xmm0" \
                : "=c"(__pxx_i) : "m"(__pxx_a), "m"(__pxx_b), "i"(n) : "xmm0", "xmm1", "cc"); \
        __pxx_i; }))
#define _mm_cmpistrm(a, b, n) \
    (__extension__ ({ \
        __m128i __pxx_a = (a), __pxx_b = (b), __pxx_r; \
        __asm__("movdqu %1, %%xmm0\n\tmovdqu %2, %%xmm1\n\tpcmpistrm %3, %%xmm1, %%xmm0\n\tmovdqu %%xmm0, %0" \
                : "=m"(__pxx_r) : "m"(__pxx_a), "m"(__pxx_b), "i"(n) : "xmm0", "xmm1", "cc"); \
        __pxx_r; }))
#define _mm_cmpestri(a, la, b, lb, n) \
    (__extension__ ({ \
        __m128i __pxx_a = (a), __pxx_b = (b); int __pxx_i, __pxx_la = (la), __pxx_lb = (lb); \
        __asm__("movdqu %1, %%xmm0\n\tmovdqu %2, %%xmm1\n\tpcmpestri %5, %%xmm1, %%xmm0" \
                : "=c"(__pxx_i) : "m"(__pxx_a), "m"(__pxx_b), "a"(__pxx_la), "d"(__pxx_lb), "i"(n) \
                : "xmm0", "xmm1", "cc"); \
        __pxx_i; }))
#define _mm_cmpestrm(a, la, b, lb, n) \
    (__extension__ ({ \
        __m128i __pxx_a = (a), __pxx_b = (b), __pxx_r; int __pxx_la = (la), __pxx_lb = (lb); \
        __asm__("movdqu %1, %%xmm0\n\tmovdqu %2, %%xmm1\n\tpcmpestrm %5, %%xmm1, %%xmm0\n\tmovdqu %%xmm0, %0" \
                : "=m"(__pxx_r) : "m"(__pxx_a), "m"(__pxx_b), "a"(__pxx_la), "d"(__pxx_lb), "i"(n) \
                : "xmm0", "xmm1", "cc"); \
        __pxx_r; }))

#include <popcntintrin.h>

#endif
