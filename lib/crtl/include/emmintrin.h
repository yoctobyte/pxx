/* SPDX-License-Identifier: Zlib */
/* <emmintrin.h>: the SSE2 intrinsics, written for pxx from the Intel
   Intrinsics Guide's descriptions (not from gcc's or clang's headers).

   __m128i is a GNU vector type, so it is passed and returned in an xmm
   register and pxx and gcc objects can hand one to each other. Each intrinsic
   is a static inline: the arithmetic ones load their operands into xmm0/xmm1
   with movdqu, run the one SSE instruction, and store the result; the moves,
   sets, shuffles by an immediate and lane extracts are plain C on the lanes.
   The results are the instruction's, bit for bit. What differs from gcc is
   the speed: every intrinsic is a load/op/store.
   feature-c-x86-simd-intrinsics-for-pixman */
#ifndef PXX_CRTL_EMMINTRIN_H
#define PXX_CRTL_EMMINTRIN_H 1

#include <xmmintrin.h>

typedef long long __m128i __attribute__((__pxx_vector_size__(16)));
typedef double __m128d __attribute__((__pxx_vector_size__(16)));

/* the lanes of a vector variable, as an array of each type */
#define __PXX_Q(v)  ((long long *)&(v))
#define __PXX_UQ(v) ((unsigned long long *)&(v))
#define __PXX_D(v)  ((int *)&(v))
#define __PXX_UD(v) ((unsigned int *)&(v))
#define __PXX_W(v)  ((short *)&(v))
#define __PXX_UW(v) ((unsigned short *)&(v))
#define __PXX_B(v)  ((signed char *)&(v))
#define __PXX_UB(v) ((unsigned char *)&(v))
#define __PXX_F(v)  ((double *)&(v))

typedef __m128i __m128i_u;

/* tells the compiler that the _mm_ names below are these functions: a call of
   one that is a single instruction becomes that instruction (compiler/cvector.inc
   CVecIntrinsic); the function stays, for its address and for a count or a
   shuffle that is no constant */
static __inline__ void __pxx_sse2_intrinsics(void) { }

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
        __PXX_UB(__r)[__i] = (__n >= 0 && __n < 16 && __i + __n < 16) ? __PXX_UB(__a)[__i + __n] : 0;
    return __r;
}
static __inline__ __m128i _mm_slli_si128(__m128i __a, int __n)
{
    __m128i __r; int __i;
    for (__i = 0; __i < 16; __i++)
        __PXX_UB(__r)[__i] = (__n >= 0 && __n < 16 && __i - __n >= 0) ? __PXX_UB(__a)[__i - __n] : 0;
    return __r;
}
#define _mm_bsrli_si128 _mm_srli_si128
#define _mm_bslli_si128 _mm_slli_si128

/* shuffles by an immediate: lane i of the result is lane (imm >> 2i) & 3 */
static __inline__ __m128i _mm_shuffle_epi32(__m128i __a, int __imm)
{
    __m128i __r; int __i;
    for (__i = 0; __i < 4; __i++) __PXX_D(__r)[__i] = __PXX_D(__a)[(__imm >> (2 * __i)) & 3];
    return __r;
}
static __inline__ __m128i _mm_shufflelo_epi16(__m128i __a, int __imm)
{
    __m128i __r = __a; int __i;
    for (__i = 0; __i < 4; __i++) __PXX_W(__r)[__i] = __PXX_W(__a)[(__imm >> (2 * __i)) & 3];
    return __r;
}
static __inline__ __m128i _mm_shufflehi_epi16(__m128i __a, int __imm)
{
    __m128i __r = __a; int __i;
    for (__i = 0; __i < 4; __i++) __PXX_W(__r)[4 + __i] = __PXX_W(__a)[4 + ((__imm >> (2 * __i)) & 3)];
    return __r;
}

static __inline__ int _mm_extract_epi16(__m128i __a, int __i) { return __PXX_UW(__a)[__i & 7]; }
static __inline__ __m128i _mm_insert_epi16(__m128i __a, int __v, int __i)
{
    __PXX_W(__a)[__i & 7] = (short)__v;
    return __a;
}

/* sets: _mm_set_* takes the highest lane first, _mm_setr_* the lowest */
static __inline__ __m128i _mm_setzero_si128(void)
{
    __m128i __r;
    __PXX_Q(__r)[0] = 0; __PXX_Q(__r)[1] = 0;
    return __r;
}
static __inline__ __m128i _mm_set_epi64x(long long __q1, long long __q0)
{
    __m128i __r;
    __PXX_Q(__r)[0] = __q0; __PXX_Q(__r)[1] = __q1;
    return __r;
}
static __inline__ __m128i _mm_set_epi32(int __d3, int __d2, int __d1, int __d0)
{
    __m128i __r;
    __PXX_D(__r)[0] = __d0; __PXX_D(__r)[1] = __d1; __PXX_D(__r)[2] = __d2; __PXX_D(__r)[3] = __d3;
    return __r;
}
static __inline__ __m128i _mm_set_epi16(short __w7, short __w6, short __w5, short __w4,
                                        short __w3, short __w2, short __w1, short __w0)
{
    __m128i __r;
    __PXX_W(__r)[0] = __w0; __PXX_W(__r)[1] = __w1; __PXX_W(__r)[2] = __w2; __PXX_W(__r)[3] = __w3;
    __PXX_W(__r)[4] = __w4; __PXX_W(__r)[5] = __w5; __PXX_W(__r)[6] = __w6; __PXX_W(__r)[7] = __w7;
    return __r;
}
static __inline__ __m128i _mm_set_epi8(char __b15, char __b14, char __b13, char __b12,
                                       char __b11, char __b10, char __b9, char __b8,
                                       char __b7, char __b6, char __b5, char __b4,
                                       char __b3, char __b2, char __b1, char __b0)
{
    __m128i __r;
    __PXX_B(__r)[0] = __b0; __PXX_B(__r)[1] = __b1; __PXX_B(__r)[2] = __b2; __PXX_B(__r)[3] = __b3;
    __PXX_B(__r)[4] = __b4; __PXX_B(__r)[5] = __b5; __PXX_B(__r)[6] = __b6; __PXX_B(__r)[7] = __b7;
    __PXX_B(__r)[8] = __b8; __PXX_B(__r)[9] = __b9; __PXX_B(__r)[10] = __b10; __PXX_B(__r)[11] = __b11;
    __PXX_B(__r)[12] = __b12; __PXX_B(__r)[13] = __b13; __PXX_B(__r)[14] = __b14; __PXX_B(__r)[15] = __b15;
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
    for (__i = 0; __i < 16; __i++) __PXX_B(__r)[__i] = __c;
    return __r;
}

/* loads and stores. _mm_load_si128 / _mm_store_si128 need 16-byte alignment
   on hardware; these copy bytes, so they do not fault where movdqa would. */
static __inline__ __m128i _mm_load_si128(const __m128i *__p) { return *__p; }
static __inline__ __m128i _mm_loadu_si128(const void *__p)
{
    __m128i __r;
    __PXX_Q(__r)[0] = ((const long long *)__p)[0]; __PXX_Q(__r)[1] = ((const long long *)__p)[1];
    return __r;
}
static __inline__ __m128i _mm_loadl_epi64(const void *__p)
{
    __m128i __r;
    __PXX_Q(__r)[0] = ((const long long *)__p)[0];
    __PXX_Q(__r)[1] = 0;
    return __r;
}
static __inline__ void _mm_store_si128(__m128i *__p, __m128i __a) { *__p = __a; }
static __inline__ void _mm_storeu_si128(void *__p, __m128i __a)
{
    ((long long *)__p)[0] = __PXX_Q(__a)[0]; ((long long *)__p)[1] = __PXX_Q(__a)[1];
}
static __inline__ void _mm_storel_epi64(void *__p, __m128i __a)
{
    ((long long *)__p)[0] = __PXX_Q(__a)[0];
}
#define _mm_stream_si128 _mm_store_si128
static __inline__ void _mm_stream_si32(int *__p, int __v) { *__p = __v; }

/* conversions between a lane and a general register */
static __inline__ __m128i _mm_cvtsi32_si128(int __d) { return _mm_set_epi32(0, 0, 0, __d); }
static __inline__ __m128i _mm_cvtsi64_si128(long long __q) { return _mm_set_epi64x(0, __q); }
static __inline__ int _mm_cvtsi128_si32(__m128i __a) { return __PXX_D(__a)[0]; }
static __inline__ long long _mm_cvtsi128_si64(__m128i __a) { return __PXX_Q(__a)[0]; }
#define _mm_cvtsi64x_si128 _mm_cvtsi64_si128
#define _mm_cvtsi128_si64x _mm_cvtsi128_si64

static __inline__ __m128i _mm_move_epi64(__m128i __a) { __PXX_Q(__a)[1] = 0; return __a; }

static __inline__ __m128i _mm_castpd_si128(__m128d __a) { __m128i __r; __PXX_Q(__r)[0] = __PXX_Q(__a)[0]; __PXX_Q(__r)[1] = __PXX_Q(__a)[1]; return __r; }
static __inline__ __m128d _mm_castsi128_pd(__m128i __a) { __m128d __r; __PXX_Q(__r)[0] = __PXX_Q(__a)[0]; __PXX_Q(__r)[1] = __PXX_Q(__a)[1]; return __r; }

static __inline__ void _mm_lfence(void) { __asm__ __volatile__("lfence" ::: "memory"); }
static __inline__ void _mm_mfence(void) { __asm__ __volatile__("mfence" ::: "memory"); }
static __inline__ void _mm_pause(void) { __asm__ __volatile__("pause"); }

/* ---- doubles ---- */
static __inline__ __m128d _mm_set_pd(double __d1, double __d0) { __m128d __r; __PXX_F(__r)[0] = __d0; __PXX_F(__r)[1] = __d1; return __r; }
static __inline__ __m128d _mm_setr_pd(double __d0, double __d1) { return _mm_set_pd(__d1, __d0); }
static __inline__ __m128d _mm_set1_pd(double __d) { return _mm_set_pd(__d, __d); }
static __inline__ __m128d _mm_set_sd(double __d) { return _mm_set_pd(0, __d); }
static __inline__ __m128d _mm_setzero_pd(void) { return _mm_set_pd(0, 0); }
static __inline__ __m128d _mm_undefined_pd(void) { return _mm_set_pd(0, 0); }
static __inline__ __m128i _mm_undefined_si128(void) { return _mm_setzero_si128(); }
#define _mm_set_pd1 _mm_set1_pd
static __inline__ __m128d _mm_move_sd(__m128d __a, __m128d __b) { __PXX_Q(__a)[0] = __PXX_Q(__b)[0]; return __a; }

static __inline__ __m128d _mm_loadu_pd(const double *__p) { return _mm_set_pd(__p[1], __p[0]); }
static __inline__ __m128d _mm_load_pd(const double *__p) { return _mm_loadu_pd(__p); }
static __inline__ __m128d _mm_load_sd(const double *__p) { return _mm_set_sd(*__p); }
static __inline__ __m128d _mm_load1_pd(const double *__p) { return _mm_set1_pd(*__p); }
static __inline__ __m128d _mm_loadr_pd(const double *__p) { return _mm_set_pd(__p[0], __p[1]); }
static __inline__ __m128d _mm_loadl_pd(__m128d __a, const double *__p) { __PXX_F(__a)[0] = *__p; return __a; }
static __inline__ __m128d _mm_loadh_pd(__m128d __a, const double *__p) { __PXX_F(__a)[1] = *__p; return __a; }
#define _mm_load_pd1 _mm_load1_pd
static __inline__ void _mm_storeu_pd(double *__p, __m128d __a) { __p[0] = __PXX_F(__a)[0]; __p[1] = __PXX_F(__a)[1]; }
static __inline__ void _mm_store_pd(double *__p, __m128d __a) { _mm_storeu_pd(__p, __a); }
static __inline__ void _mm_store_sd(double *__p, __m128d __a) { *__p = __PXX_F(__a)[0]; }
static __inline__ void _mm_store1_pd(double *__p, __m128d __a) { __p[0] = __p[1] = __PXX_F(__a)[0]; }
static __inline__ void _mm_storer_pd(double *__p, __m128d __a) { __p[0] = __PXX_F(__a)[1]; __p[1] = __PXX_F(__a)[0]; }
static __inline__ void _mm_storel_pd(double *__p, __m128d __a) { *__p = __PXX_F(__a)[0]; }
static __inline__ void _mm_storeh_pd(double *__p, __m128d __a) { *__p = __PXX_F(__a)[1]; }
#define _mm_store_pd1 _mm_store1_pd
#define _mm_stream_pd _mm_store_pd

static __inline__ __m128d _mm_add_pd(__m128d __a, __m128d __b) { return __a + __b; }
static __inline__ __m128d _mm_add_sd(__m128d __a, __m128d __b) { __PXX_F(__a)[0] = __PXX_F(__a)[0] + __PXX_F(__b)[0]; return __a; }
static __inline__ __m128d _mm_sub_pd(__m128d __a, __m128d __b) { return __a - __b; }
static __inline__ __m128d _mm_sub_sd(__m128d __a, __m128d __b) { __PXX_F(__a)[0] = __PXX_F(__a)[0] - __PXX_F(__b)[0]; return __a; }
static __inline__ __m128d _mm_mul_pd(__m128d __a, __m128d __b) { return __a * __b; }
static __inline__ __m128d _mm_mul_sd(__m128d __a, __m128d __b) { __PXX_F(__a)[0] = __PXX_F(__a)[0] * __PXX_F(__b)[0]; return __a; }
static __inline__ __m128d _mm_div_pd(__m128d __a, __m128d __b) { return __a / __b; }
static __inline__ __m128d _mm_div_sd(__m128d __a, __m128d __b) { __PXX_F(__a)[0] = __PXX_F(__a)[0] / __PXX_F(__b)[0]; return __a; }
__PXX_SSE_BIN(__m128d, _mm_min_pd, "minpd")
__PXX_SSE_BIN(__m128d, _mm_min_sd, "minsd")
__PXX_SSE_BIN(__m128d, _mm_max_pd, "maxpd")
__PXX_SSE_BIN(__m128d, _mm_max_sd, "maxsd")
__PXX_SSE_BIN(__m128d, _mm_and_pd, "andpd")
__PXX_SSE_BIN(__m128d, _mm_andnot_pd, "andnpd")
__PXX_SSE_BIN(__m128d, _mm_or_pd, "orpd")
__PXX_SSE_BIN(__m128d, _mm_xor_pd, "xorpd")
__PXX_SSE_BIN(__m128d, _mm_unpacklo_pd, "unpcklpd")
__PXX_SSE_BIN(__m128d, _mm_unpackhi_pd, "unpckhpd")

/* compares: all ones in a lane where it holds. gt and ge are lt and le
   with the operands swapped, the instruction set has no others */
__PXX_SSE_BIN(__m128d, _mm_cmpeq_pd, "cmpeqpd")
__PXX_SSE_BIN(__m128d, _mm_cmpeq_sd, "cmpeqsd")
__PXX_SSE_BIN(__m128d, _mm_cmplt_pd, "cmpltpd")
__PXX_SSE_BIN(__m128d, _mm_cmplt_sd, "cmpltsd")
__PXX_SSE_BIN(__m128d, _mm_cmple_pd, "cmplepd")
__PXX_SSE_BIN(__m128d, _mm_cmple_sd, "cmplesd")
__PXX_SSE_BIN(__m128d, _mm_cmpunord_pd, "cmpunordpd")
__PXX_SSE_BIN(__m128d, _mm_cmpunord_sd, "cmpunordsd")
__PXX_SSE_BIN(__m128d, _mm_cmpneq_pd, "cmpneqpd")
__PXX_SSE_BIN(__m128d, _mm_cmpneq_sd, "cmpneqsd")
__PXX_SSE_BIN(__m128d, _mm_cmpnlt_pd, "cmpnltpd")
__PXX_SSE_BIN(__m128d, _mm_cmpnlt_sd, "cmpnltsd")
__PXX_SSE_BIN(__m128d, _mm_cmpnle_pd, "cmpnlepd")
__PXX_SSE_BIN(__m128d, _mm_cmpnle_sd, "cmpnlesd")
__PXX_SSE_BIN(__m128d, _mm_cmpord_pd, "cmpordpd")
__PXX_SSE_BIN(__m128d, _mm_cmpord_sd, "cmpordsd")
static __inline__ __m128d _mm_cmpgt_pd(__m128d __a, __m128d __b) { return _mm_cmplt_pd(__b, __a); }
static __inline__ __m128d _mm_cmpgt_sd(__m128d __a, __m128d __b) { return _mm_move_sd(__a, _mm_cmplt_sd(__b, __a)); }
static __inline__ __m128d _mm_cmpge_pd(__m128d __a, __m128d __b) { return _mm_cmple_pd(__b, __a); }
static __inline__ __m128d _mm_cmpge_sd(__m128d __a, __m128d __b) { return _mm_move_sd(__a, _mm_cmple_sd(__b, __a)); }
static __inline__ __m128d _mm_cmpngt_pd(__m128d __a, __m128d __b) { return _mm_cmpnlt_pd(__b, __a); }
static __inline__ __m128d _mm_cmpngt_sd(__m128d __a, __m128d __b) { return _mm_move_sd(__a, _mm_cmpnlt_sd(__b, __a)); }
static __inline__ __m128d _mm_cmpnge_pd(__m128d __a, __m128d __b) { return _mm_cmpnle_pd(__b, __a); }
static __inline__ __m128d _mm_cmpnge_sd(__m128d __a, __m128d __b) { return _mm_move_sd(__a, _mm_cmpnle_sd(__b, __a)); }

/* the low lanes compared, 0 or 1 */
static __inline__ int _mm_comieq_sd(__m128d __a, __m128d __b) { return __PXX_F(__a)[0] == __PXX_F(__b)[0]; }
static __inline__ int _mm_ucomieq_sd(__m128d __a, __m128d __b) { return __PXX_F(__a)[0] == __PXX_F(__b)[0]; }
static __inline__ int _mm_comilt_sd(__m128d __a, __m128d __b) { return __PXX_F(__a)[0] < __PXX_F(__b)[0]; }
static __inline__ int _mm_ucomilt_sd(__m128d __a, __m128d __b) { return __PXX_F(__a)[0] < __PXX_F(__b)[0]; }
static __inline__ int _mm_comile_sd(__m128d __a, __m128d __b) { return __PXX_F(__a)[0] <= __PXX_F(__b)[0]; }
static __inline__ int _mm_ucomile_sd(__m128d __a, __m128d __b) { return __PXX_F(__a)[0] <= __PXX_F(__b)[0]; }
static __inline__ int _mm_comigt_sd(__m128d __a, __m128d __b) { return __PXX_F(__a)[0] > __PXX_F(__b)[0]; }
static __inline__ int _mm_ucomigt_sd(__m128d __a, __m128d __b) { return __PXX_F(__a)[0] > __PXX_F(__b)[0]; }
static __inline__ int _mm_comige_sd(__m128d __a, __m128d __b) { return __PXX_F(__a)[0] >= __PXX_F(__b)[0]; }
static __inline__ int _mm_ucomige_sd(__m128d __a, __m128d __b) { return __PXX_F(__a)[0] >= __PXX_F(__b)[0]; }
static __inline__ int _mm_comineq_sd(__m128d __a, __m128d __b) { return __PXX_F(__a)[0] != __PXX_F(__b)[0]; }
static __inline__ int _mm_ucomineq_sd(__m128d __a, __m128d __b) { return __PXX_F(__a)[0] != __PXX_F(__b)[0]; }

__PXX_SSE_UN(__m128d, _mm_sqrt_pd, __m128d, "sqrtpd")
/* the square root of b's low lane, a's high one */
static __inline__ __m128d _mm_sqrt_sd(__m128d __a, __m128d __b) { return _mm_move_sd(__a, _mm_sqrt_pd(_mm_move_sd(_mm_setzero_pd(), __b))); }
#define _MM_SHUFFLE2(x, y) (((x) << 1) | (y))
static __inline__ __m128d _mm_shuffle_pd(__m128d __a, __m128d __b, int __n)
{
    __m128d __r;
    __PXX_Q(__r)[0] = __PXX_Q(__a)[__n & 1]; __PXX_Q(__r)[1] = __PXX_Q(__b)[(__n >> 1) & 1];
    return __r;
}
static __inline__ int _mm_movemask_pd(__m128d __a) { return (int)(__PXX_UQ(__a)[0] >> 63 | __PXX_UQ(__a)[1] >> 63 << 1); }

/* the same bits as another type */
static __inline__ __m128 _mm_castsi128_ps(__m128i __a) { return *(__m128 *)&__a; }
static __inline__ __m128i _mm_castps_si128(__m128 __a) { return *(__m128i *)&__a; }
static __inline__ __m128 _mm_castpd_ps(__m128d __a) { return *(__m128 *)&__a; }
static __inline__ __m128d _mm_castps_pd(__m128 __a) { return *(__m128d *)&__a; }

/* conversions; the ones without a second t round as the control register says */
__PXX_SSE_UN(__m128, _mm_cvtepi32_ps, __m128i, "cvtdq2ps")
__PXX_SSE_UN(__m128d, _mm_cvtepi32_pd, __m128i, "cvtdq2pd")
__PXX_SSE_UN(__m128i, _mm_cvtps_epi32, __m128, "cvtps2dq")
__PXX_SSE_UN(__m128i, _mm_cvttps_epi32, __m128, "cvttps2dq")
__PXX_SSE_UN(__m128i, _mm_cvtpd_epi32, __m128d, "cvtpd2dq")
__PXX_SSE_UN(__m128i, _mm_cvttpd_epi32, __m128d, "cvttpd2dq")
__PXX_SSE_UN(__m128, _mm_cvtpd_ps, __m128d, "cvtpd2ps")
__PXX_SSE_UN(__m128d, _mm_cvtps_pd, __m128, "cvtps2pd")
__PXX_SSE_TOINT(int, _mm_cvtsd_si32, __m128d, "cvtsd2si")
__PXX_SSE_TOINT(long long, _mm_cvtsd_si64, __m128d, "cvtsd2si")
__PXX_SSE_TOINT(int, _mm_cvttsd_si32, __m128d, "cvttsd2si")
__PXX_SSE_TOINT(long long, _mm_cvttsd_si64, __m128d, "cvttsd2si")
static __inline__ double _mm_cvtsd_f64(__m128d __a) { return __PXX_F(__a)[0]; }
static __inline__ __m128d _mm_cvtsi32_sd(__m128d __a, int __v) { __PXX_F(__a)[0] = __v; return __a; }
static __inline__ __m128d _mm_cvtsi64_sd(__m128d __a, long long __v) { __PXX_F(__a)[0] = __v; return __a; }
static __inline__ __m128 _mm_cvtsd_ss(__m128 __a, __m128d __b) { __PXX_S(__a)[0] = __PXX_F(__b)[0]; return __a; }
static __inline__ __m128d _mm_cvtss_sd(__m128d __a, __m128 __b) { __PXX_F(__a)[0] = __PXX_S(__b)[0]; return __a; }
#define _mm_cvtsd_si64x _mm_cvtsd_si64
#define _mm_cvttsd_si64x _mm_cvttsd_si64
#define _mm_cvtsi64x_sd _mm_cvtsi64_sd

/* ---- integers: shifts by a register's count, small loads and stores ---- */
__PXX_SSE2_BIN(_mm_sll_epi16, "psllw")
__PXX_SSE2_BIN(_mm_sll_epi32, "pslld")
__PXX_SSE2_BIN(_mm_sll_epi64, "psllq")
__PXX_SSE2_BIN(_mm_srl_epi16, "psrlw")
__PXX_SSE2_BIN(_mm_srl_epi32, "psrld")
__PXX_SSE2_BIN(_mm_srl_epi64, "psrlq")
__PXX_SSE2_BIN(_mm_sra_epi16, "psraw")
__PXX_SSE2_BIN(_mm_sra_epi32, "psrad")
static __inline__ __m128i _mm_loadu_si64(const void *__p) { return _mm_loadl_epi64(__p); }
static __inline__ __m128i _mm_loadu_si32(const void *__p) { return _mm_cvtsi32_si128(*(const int *)__p); }
static __inline__ __m128i _mm_loadu_si16(const void *__p) { return _mm_cvtsi32_si128(*(const unsigned short *)__p); }
static __inline__ void _mm_storeu_si64(void *__p, __m128i __a) { *(long long *)__p = __PXX_Q(__a)[0]; }
static __inline__ void _mm_storeu_si32(void *__p, __m128i __a) { *(int *)__p = __PXX_D(__a)[0]; }
static __inline__ void _mm_storeu_si16(void *__p, __m128i __a) { *(short *)__p = __PXX_W(__a)[0]; }
static __inline__ void _mm_stream_si64(long long *__p, long long __v) { *__p = __v; }
static __inline__ void _mm_maskmoveu_si128(__m128i __a, __m128i __m, char *__p)
{
    int __i;
    for (__i = 0; __i < 16; __i++) if (__PXX_B(__m)[__i] < 0) __p[__i] = __PXX_B(__a)[__i];
}
static __inline__ void _mm_clflush(const void *__p) { __asm__ __volatile__("clflush %0" : : "m"(*(const char *)__p)); }

static __inline__ __m128i _mm_setr_epi8(char __b0, char __b1, char __b2, char __b3, char __b4, char __b5, char __b6, char __b7,
                                        char __b8, char __b9, char __b10, char __b11, char __b12, char __b13, char __b14, char __b15)
{
    return _mm_set_epi8(__b15, __b14, __b13, __b12, __b11, __b10, __b9, __b8, __b7, __b6, __b5, __b4, __b3, __b2, __b1, __b0);
}

#endif
