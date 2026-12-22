/* SPDX-License-Identifier: Zlib */
/* <emmintrin.h>: the SSE2 integer intrinsics, written for pxx from the Intel
   Intrinsics Guide's descriptions (not from gcc's or clang's headers).

   pxx has no vector types, so __m128i is a 16-byte, 16-aligned union, passed
   and returned in memory like any struct. Each intrinsic is a static inline:
   the arithmetic ones load their operands into xmm0/xmm1 with movdqu, run
   the one SSE instruction, and store the result; the moves, sets, shuffles by
   an immediate and lane extracts are plain C on the lanes. The results are the
   instruction's, bit for bit. What differs from gcc is the speed (every
   intrinsic is a load/op/store) and the ABI: a __m128i argument of an
   EXTERNAL function goes in memory here and in xmm under gcc, so do not mix
   pxx and gcc objects that pass __m128i across.
   feature-c-x86-simd-intrinsics-for-pixman */
#ifndef PXX_CRTL_EMMINTRIN_H
#define PXX_CRTL_EMMINTRIN_H 1

#include <xmmintrin.h>

typedef union {
    long long __q[2];
    unsigned long long __uq[2];
    int __d[4];
    unsigned int __ud[4];
    short __w[8];
    unsigned short __uw[8];
    signed char __b[16];
    unsigned char __ub[16];
    double __f[2];
} __attribute__((aligned(16))) __m128i;

typedef union {
    double __f[2];
    long long __q[2];
} __attribute__((aligned(16))) __m128d;

typedef __m128i __m128i_u;

/* r = a OP b, one SSE instruction on xmm0 (a) and xmm1 (b) */
#define __PXX_SSE2_BIN(name, insn) \
static __inline__ __m128i name(__m128i __a, __m128i __b) \
{ \
    __m128i __r; \
    __asm__("movdqu %1, %%xmm0\n\tmovdqu %2, %%xmm1\n\t" insn " %%xmm1, %%xmm0\n\tmovdqu %%xmm0, %0" \
            : "=m"(__r) : "m"(__a), "m"(__b) : "xmm0", "xmm1"); \
    return __r; \
}

/* r = a SHIFT n, the by-xmm-count form: a count past the lane width gives 0
   (or all sign bits for the arithmetic shifts), as the instruction does */
#define __PXX_SSE2_SHIFT(name, insn) \
static __inline__ __m128i name(__m128i __a, int __n) \
{ \
    __m128i __r; \
    __asm__("movdqu %1, %%xmm0\n\tmovd %2, %%xmm1\n\t" insn " %%xmm1, %%xmm0\n\tmovdqu %%xmm0, %0" \
            : "=m"(__r) : "m"(__a), "r"(__n) : "xmm0", "xmm1"); \
    return __r; \
}

__PXX_SSE2_BIN(_mm_add_epi8, "paddb")
__PXX_SSE2_BIN(_mm_add_epi16, "paddw")
__PXX_SSE2_BIN(_mm_add_epi32, "paddd")
__PXX_SSE2_BIN(_mm_add_epi64, "paddq")
__PXX_SSE2_BIN(_mm_adds_epi8, "paddsb")
__PXX_SSE2_BIN(_mm_adds_epi16, "paddsw")
__PXX_SSE2_BIN(_mm_adds_epu8, "paddusb")
__PXX_SSE2_BIN(_mm_adds_epu16, "paddusw")
__PXX_SSE2_BIN(_mm_sub_epi8, "psubb")
__PXX_SSE2_BIN(_mm_sub_epi16, "psubw")
__PXX_SSE2_BIN(_mm_sub_epi32, "psubd")
__PXX_SSE2_BIN(_mm_sub_epi64, "psubq")
__PXX_SSE2_BIN(_mm_subs_epi8, "psubsb")
__PXX_SSE2_BIN(_mm_subs_epi16, "psubsw")
__PXX_SSE2_BIN(_mm_subs_epu8, "psubusb")
__PXX_SSE2_BIN(_mm_subs_epu16, "psubusw")
__PXX_SSE2_BIN(_mm_mullo_epi16, "pmullw")
__PXX_SSE2_BIN(_mm_mulhi_epi16, "pmulhw")
__PXX_SSE2_BIN(_mm_mulhi_epu16, "pmulhuw")
__PXX_SSE2_BIN(_mm_mul_epu32, "pmuludq")
__PXX_SSE2_BIN(_mm_madd_epi16, "pmaddwd")
__PXX_SSE2_BIN(_mm_sad_epu8, "psadbw")
__PXX_SSE2_BIN(_mm_avg_epu8, "pavgb")
__PXX_SSE2_BIN(_mm_avg_epu16, "pavgw")
__PXX_SSE2_BIN(_mm_min_epu8, "pminub")
__PXX_SSE2_BIN(_mm_max_epu8, "pmaxub")
__PXX_SSE2_BIN(_mm_min_epi16, "pminsw")
__PXX_SSE2_BIN(_mm_max_epi16, "pmaxsw")
__PXX_SSE2_BIN(_mm_packs_epi16, "packsswb")
__PXX_SSE2_BIN(_mm_packs_epi32, "packssdw")
__PXX_SSE2_BIN(_mm_packus_epi16, "packuswb")
__PXX_SSE2_BIN(_mm_unpacklo_epi8, "punpcklbw")
__PXX_SSE2_BIN(_mm_unpacklo_epi16, "punpcklwd")
__PXX_SSE2_BIN(_mm_unpacklo_epi32, "punpckldq")
__PXX_SSE2_BIN(_mm_unpacklo_epi64, "punpcklqdq")
__PXX_SSE2_BIN(_mm_unpackhi_epi8, "punpckhbw")
__PXX_SSE2_BIN(_mm_unpackhi_epi16, "punpckhwd")
__PXX_SSE2_BIN(_mm_unpackhi_epi32, "punpckhdq")
__PXX_SSE2_BIN(_mm_unpackhi_epi64, "punpckhqdq")
__PXX_SSE2_BIN(_mm_cmpeq_epi8, "pcmpeqb")
__PXX_SSE2_BIN(_mm_cmpeq_epi16, "pcmpeqw")
__PXX_SSE2_BIN(_mm_cmpeq_epi32, "pcmpeqd")
__PXX_SSE2_BIN(_mm_cmpgt_epi8, "pcmpgtb")
__PXX_SSE2_BIN(_mm_cmpgt_epi16, "pcmpgtw")
__PXX_SSE2_BIN(_mm_cmpgt_epi32, "pcmpgtd")
__PXX_SSE2_BIN(_mm_and_si128, "pand")
__PXX_SSE2_BIN(_mm_andnot_si128, "pandn")
__PXX_SSE2_BIN(_mm_or_si128, "por")
__PXX_SSE2_BIN(_mm_xor_si128, "pxor")

/* a < b is b > a */
static __inline__ __m128i _mm_cmplt_epi8(__m128i __a, __m128i __b) { return _mm_cmpgt_epi8(__b, __a); }
static __inline__ __m128i _mm_cmplt_epi16(__m128i __a, __m128i __b) { return _mm_cmpgt_epi16(__b, __a); }
static __inline__ __m128i _mm_cmplt_epi32(__m128i __a, __m128i __b) { return _mm_cmpgt_epi32(__b, __a); }

__PXX_SSE2_SHIFT(_mm_srli_epi16, "psrlw")
__PXX_SSE2_SHIFT(_mm_srli_epi32, "psrld")
__PXX_SSE2_SHIFT(_mm_srli_epi64, "psrlq")
__PXX_SSE2_SHIFT(_mm_srai_epi16, "psraw")
__PXX_SSE2_SHIFT(_mm_srai_epi32, "psrad")
__PXX_SSE2_SHIFT(_mm_slli_epi16, "psllw")
__PXX_SSE2_SHIFT(_mm_slli_epi32, "pslld")
__PXX_SSE2_SHIFT(_mm_slli_epi64, "psllq")

static __inline__ int _mm_movemask_epi8(__m128i __a)
{
    int __r;
    __asm__("movdqu %1, %%xmm0\n\tpmovmskb %%xmm0, %0" : "=r"(__r) : "m"(__a) : "xmm0");
    return __r;
}

/* the byte shifts of the whole register, by an immediate */
static __inline__ __m128i _mm_srli_si128(__m128i __a, int __n)
{
    __m128i __r; int __i;
    for (__i = 0; __i < 16; __i++)
        __r.__ub[__i] = (__n >= 0 && __n < 16 && __i + __n < 16) ? __a.__ub[__i + __n] : 0;
    return __r;
}
static __inline__ __m128i _mm_slli_si128(__m128i __a, int __n)
{
    __m128i __r; int __i;
    for (__i = 0; __i < 16; __i++)
        __r.__ub[__i] = (__n >= 0 && __n < 16 && __i - __n >= 0) ? __a.__ub[__i - __n] : 0;
    return __r;
}
#define _mm_bsrli_si128 _mm_srli_si128
#define _mm_bslli_si128 _mm_slli_si128

/* shuffles by an immediate: lane i of the result is lane (imm >> 2i) & 3 */
static __inline__ __m128i _mm_shuffle_epi32(__m128i __a, int __imm)
{
    __m128i __r; int __i;
    for (__i = 0; __i < 4; __i++) __r.__d[__i] = __a.__d[(__imm >> (2 * __i)) & 3];
    return __r;
}
static __inline__ __m128i _mm_shufflelo_epi16(__m128i __a, int __imm)
{
    __m128i __r = __a; int __i;
    for (__i = 0; __i < 4; __i++) __r.__w[__i] = __a.__w[(__imm >> (2 * __i)) & 3];
    return __r;
}
static __inline__ __m128i _mm_shufflehi_epi16(__m128i __a, int __imm)
{
    __m128i __r = __a; int __i;
    for (__i = 0; __i < 4; __i++) __r.__w[4 + __i] = __a.__w[4 + ((__imm >> (2 * __i)) & 3)];
    return __r;
}

static __inline__ int _mm_extract_epi16(__m128i __a, int __i) { return __a.__uw[__i & 7]; }
static __inline__ __m128i _mm_insert_epi16(__m128i __a, int __v, int __i)
{
    __a.__w[__i & 7] = (short)__v;
    return __a;
}

/* sets: _mm_set_* takes the highest lane first, _mm_setr_* the lowest */
static __inline__ __m128i _mm_setzero_si128(void)
{
    __m128i __r;
    __r.__q[0] = 0; __r.__q[1] = 0;
    return __r;
}
static __inline__ __m128i _mm_set_epi64x(long long __q1, long long __q0)
{
    __m128i __r;
    __r.__q[0] = __q0; __r.__q[1] = __q1;
    return __r;
}
static __inline__ __m128i _mm_set_epi32(int __d3, int __d2, int __d1, int __d0)
{
    __m128i __r;
    __r.__d[0] = __d0; __r.__d[1] = __d1; __r.__d[2] = __d2; __r.__d[3] = __d3;
    return __r;
}
static __inline__ __m128i _mm_set_epi16(short __w7, short __w6, short __w5, short __w4,
                                        short __w3, short __w2, short __w1, short __w0)
{
    __m128i __r;
    __r.__w[0] = __w0; __r.__w[1] = __w1; __r.__w[2] = __w2; __r.__w[3] = __w3;
    __r.__w[4] = __w4; __r.__w[5] = __w5; __r.__w[6] = __w6; __r.__w[7] = __w7;
    return __r;
}
static __inline__ __m128i _mm_set_epi8(char __b15, char __b14, char __b13, char __b12,
                                       char __b11, char __b10, char __b9, char __b8,
                                       char __b7, char __b6, char __b5, char __b4,
                                       char __b3, char __b2, char __b1, char __b0)
{
    __m128i __r;
    __r.__b[0] = __b0; __r.__b[1] = __b1; __r.__b[2] = __b2; __r.__b[3] = __b3;
    __r.__b[4] = __b4; __r.__b[5] = __b5; __r.__b[6] = __b6; __r.__b[7] = __b7;
    __r.__b[8] = __b8; __r.__b[9] = __b9; __r.__b[10] = __b10; __r.__b[11] = __b11;
    __r.__b[12] = __b12; __r.__b[13] = __b13; __r.__b[14] = __b14; __r.__b[15] = __b15;
    return __r;
}
static __inline__ __m128i _mm_setr_epi32(int __d0, int __d1, int __d2, int __d3)
{
    return _mm_set_epi32(__d3, __d2, __d1, __d0);
}
static __inline__ __m128i _mm_setr_epi16(short __w0, short __w1, short __w2, short __w3,
                                         short __w4, short __w5, short __w6, short __w7)
{
    return _mm_set_epi16(__w7, __w6, __w5, __w4, __w3, __w2, __w1, __w0);
}
static __inline__ __m128i _mm_set1_epi64x(long long __q) { return _mm_set_epi64x(__q, __q); }
static __inline__ __m128i _mm_set1_epi32(int __d) { return _mm_set_epi32(__d, __d, __d, __d); }
static __inline__ __m128i _mm_set1_epi16(short __w)
{
    return _mm_set_epi16(__w, __w, __w, __w, __w, __w, __w, __w);
}
static __inline__ __m128i _mm_set1_epi8(char __c)
{
    __m128i __r; int __i;
    for (__i = 0; __i < 16; __i++) __r.__b[__i] = __c;
    return __r;
}

/* loads and stores. _mm_load_si128 / _mm_store_si128 need 16-byte alignment
   on hardware; these copy bytes, so they do not fault where movdqa would. */
static __inline__ __m128i _mm_load_si128(const __m128i *__p) { return *__p; }
static __inline__ __m128i _mm_loadu_si128(const void *__p)
{
    __m128i __r; int __i;
    for (__i = 0; __i < 16; __i++) __r.__ub[__i] = ((const unsigned char *)__p)[__i];
    return __r;
}
static __inline__ __m128i _mm_loadl_epi64(const void *__p)
{
    __m128i __r; int __i;
    for (__i = 0; __i < 8; __i++) __r.__ub[__i] = ((const unsigned char *)__p)[__i];
    __r.__q[1] = 0;
    return __r;
}
static __inline__ void _mm_store_si128(__m128i *__p, __m128i __a) { *__p = __a; }
static __inline__ void _mm_storeu_si128(void *__p, __m128i __a)
{
    int __i;
    for (__i = 0; __i < 16; __i++) ((unsigned char *)__p)[__i] = __a.__ub[__i];
}
static __inline__ void _mm_storel_epi64(void *__p, __m128i __a)
{
    int __i;
    for (__i = 0; __i < 8; __i++) ((unsigned char *)__p)[__i] = __a.__ub[__i];
}
#define _mm_stream_si128 _mm_store_si128
static __inline__ void _mm_stream_si32(int *__p, int __v) { *__p = __v; }

/* conversions between a lane and a general register */
static __inline__ __m128i _mm_cvtsi32_si128(int __d) { return _mm_set_epi32(0, 0, 0, __d); }
static __inline__ __m128i _mm_cvtsi64_si128(long long __q) { return _mm_set_epi64x(0, __q); }
static __inline__ int _mm_cvtsi128_si32(__m128i __a) { return __a.__d[0]; }
static __inline__ long long _mm_cvtsi128_si64(__m128i __a) { return __a.__q[0]; }
#define _mm_cvtsi64x_si128 _mm_cvtsi64_si128
#define _mm_cvtsi128_si64x _mm_cvtsi128_si64

static __inline__ __m128i _mm_move_epi64(__m128i __a) { __a.__q[1] = 0; return __a; }

static __inline__ __m128i _mm_castpd_si128(__m128d __a) { __m128i __r; __r.__q[0] = __a.__q[0]; __r.__q[1] = __a.__q[1]; return __r; }
static __inline__ __m128d _mm_castsi128_pd(__m128i __a) { __m128d __r; __r.__q[0] = __a.__q[0]; __r.__q[1] = __a.__q[1]; return __r; }

static __inline__ void _mm_lfence(void) { __asm__ __volatile__("lfence" ::: "memory"); }
static __inline__ void _mm_mfence(void) { __asm__ __volatile__("mfence" ::: "memory"); }
static __inline__ void _mm_pause(void) { __asm__ __volatile__("pause"); }

#endif
