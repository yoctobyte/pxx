/* SPDX-License-Identifier: Zlib */
/* <xmmintrin.h>: SSE, written for pxx from the Intel Intrinsics Guide. The
   types are GNU vector types, as in <emmintrin.h>. Not here: the operations
   on __m64 (_mm_avg_pu8, _mm_cvtps_pi32 and the like), which use MMX.
   feature-c-x86-simd-intrinsics-for-pixman */
#ifndef PXX_CRTL_XMMINTRIN_H
#define PXX_CRTL_XMMINTRIN_H 1

#include <mmintrin.h>

typedef float __m128 __attribute__((__pxx_vector_size__(16)));

#define _MM_SHUFFLE(z, y, x, w) (((z) << 6) | ((y) << 4) | ((x) << 2) | (w))

#define _MM_HINT_NTA 0
#define _MM_HINT_T0 1
#define _MM_HINT_T1 2
#define _MM_HINT_T2 3
/* a hint only: nothing to do for correctness */
#define _mm_prefetch(p, hint) ((void)(p))

static __inline__ void _mm_sfence(void) { __asm__ __volatile__("sfence" ::: "memory"); }

/* the lanes of a float vector variable */
#define __PXX_S(v)  ((float *)&(v))

/* r = a OP b, one instruction on xmm0 (a) and xmm1 (b) */
#define __PXX_SSE_BIN(T, name, insn) \
static __inline__ T name(T __a, T __b) \
{ \
    T __r; \
    __asm__("movups %1, %%xmm0\n\tmovups %2, %%xmm1\n\t" insn " %%xmm1, %%xmm0\n\tmovups %%xmm0, %0" \
            : "=m"(__r) : "m"(__a), "m"(__b) : "xmm0", "xmm1"); \
    return __r; \
}
/* r = OP a, from one vector type to another */
#define __PXX_SSE_UN(R, name, T, insn) \
static __inline__ R name(T __a) \
{ \
    R __r; \
    __asm__("movups %1, %%xmm0\n\t" insn " %%xmm0, %%xmm0\n\tmovups %%xmm0, %0" \
            : "=m"(__r) : "m"(__a) : "xmm0"); \
    return __r; \
}
/* the low lane as an integer */
#define __PXX_SSE_TOINT(R, name, T, insn) \
static __inline__ R name(T __a) \
{ \
    R __r; \
    __asm__("movups %1, %%xmm0\n\t" insn " %%xmm0, %0" : "=r"(__r) : "m"(__a) : "xmm0"); \
    return __r; \
}

static __inline__ __m128 _mm_set_ps(float __f3, float __f2, float __f1, float __f0)
{
    __m128 __r;
    __PXX_S(__r)[0] = __f0; __PXX_S(__r)[1] = __f1; __PXX_S(__r)[2] = __f2; __PXX_S(__r)[3] = __f3;
    return __r;
}
static __inline__ __m128 _mm_setr_ps(float __f0, float __f1, float __f2, float __f3) { return _mm_set_ps(__f3, __f2, __f1, __f0); }
static __inline__ __m128 _mm_set1_ps(float __f) { return _mm_set_ps(__f, __f, __f, __f); }
static __inline__ __m128 _mm_set_ss(float __f) { return _mm_set_ps(0, 0, 0, __f); }
static __inline__ __m128 _mm_setzero_ps(void) { return _mm_set_ps(0, 0, 0, 0); }
static __inline__ __m128 _mm_undefined_ps(void) { return _mm_set_ps(0, 0, 0, 0); }
#define _mm_set_ps1 _mm_set1_ps
static __inline__ __m128 _mm_move_ss(__m128 __a, __m128 __b) { ((int *)&__a)[0] = ((int *)&__b)[0]; return __a; }

/* loads and stores; the aligned ones do not fault on a misaligned address */
static __inline__ __m128 _mm_loadu_ps(const float *__p)
{
    __m128 __r;
    ((long long *)&__r)[0] = ((const long long *)__p)[0]; ((long long *)&__r)[1] = ((const long long *)__p)[1];
    return __r;
}
static __inline__ void _mm_storeu_ps(float *__p, __m128 __a)
{
    ((long long *)__p)[0] = ((long long *)&__a)[0]; ((long long *)__p)[1] = ((long long *)&__a)[1];
}
static __inline__ __m128 _mm_load_ps(const float *__p) { return _mm_loadu_ps(__p); }
static __inline__ __m128 _mm_load_ss(const float *__p) { return _mm_set_ss(*__p); }
static __inline__ __m128 _mm_load1_ps(const float *__p) { return _mm_set1_ps(*__p); }
static __inline__ __m128 _mm_loadr_ps(const float *__p) { return _mm_set_ps(__p[0], __p[1], __p[2], __p[3]); }
#define _mm_load_ps1 _mm_load1_ps
static __inline__ void _mm_store_ps(float *__p, __m128 __a) { _mm_storeu_ps(__p, __a); }
static __inline__ void _mm_store_ss(float *__p, __m128 __a) { *__p = __PXX_S(__a)[0]; }
static __inline__ void _mm_store1_ps(float *__p, __m128 __a) { __p[0] = __p[1] = __p[2] = __p[3] = __PXX_S(__a)[0]; }
static __inline__ void _mm_storer_ps(float *__p, __m128 __a)
{
    __p[0] = __PXX_S(__a)[3]; __p[1] = __PXX_S(__a)[2]; __p[2] = __PXX_S(__a)[1]; __p[3] = __PXX_S(__a)[0];
}
#define _mm_store_ps1 _mm_store1_ps
#define _mm_stream_ps _mm_store_ps
static __inline__ __m128 _mm_loadl_pi(__m128 __a, const __m64 *__p) { ((long long *)&__a)[0] = *(const long long *)__p; return __a; }
static __inline__ __m128 _mm_loadh_pi(__m128 __a, const __m64 *__p) { ((long long *)&__a)[1] = *(const long long *)__p; return __a; }
static __inline__ void _mm_storel_pi(__m64 *__p, __m128 __a) { *(long long *)__p = ((long long *)&__a)[0]; }
static __inline__ void _mm_storeh_pi(__m64 *__p, __m128 __a) { *(long long *)__p = ((long long *)&__a)[1]; }

static __inline__ __m128 _mm_add_ps(__m128 __a, __m128 __b) { return __a + __b; }
static __inline__ __m128 _mm_add_ss(__m128 __a, __m128 __b) { __PXX_S(__a)[0] = __PXX_S(__a)[0] + __PXX_S(__b)[0]; return __a; }
static __inline__ __m128 _mm_sub_ps(__m128 __a, __m128 __b) { return __a - __b; }
static __inline__ __m128 _mm_sub_ss(__m128 __a, __m128 __b) { __PXX_S(__a)[0] = __PXX_S(__a)[0] - __PXX_S(__b)[0]; return __a; }
static __inline__ __m128 _mm_mul_ps(__m128 __a, __m128 __b) { return __a * __b; }
static __inline__ __m128 _mm_mul_ss(__m128 __a, __m128 __b) { __PXX_S(__a)[0] = __PXX_S(__a)[0] * __PXX_S(__b)[0]; return __a; }
static __inline__ __m128 _mm_div_ps(__m128 __a, __m128 __b) { return __a / __b; }
static __inline__ __m128 _mm_div_ss(__m128 __a, __m128 __b) { __PXX_S(__a)[0] = __PXX_S(__a)[0] / __PXX_S(__b)[0]; return __a; }
__PXX_SSE_BIN(__m128, _mm_min_ps, "minps")
__PXX_SSE_BIN(__m128, _mm_min_ss, "minss")
__PXX_SSE_BIN(__m128, _mm_max_ps, "maxps")
__PXX_SSE_BIN(__m128, _mm_max_ss, "maxss")
__PXX_SSE_BIN(__m128, _mm_and_ps, "andps")
__PXX_SSE_BIN(__m128, _mm_andnot_ps, "andnps")
__PXX_SSE_BIN(__m128, _mm_or_ps, "orps")
__PXX_SSE_BIN(__m128, _mm_xor_ps, "xorps")
__PXX_SSE_BIN(__m128, _mm_unpacklo_ps, "unpcklps")
__PXX_SSE_BIN(__m128, _mm_unpackhi_ps, "unpckhps")

/* compares: all ones in a lane where it holds. gt and ge are lt and le
   with the operands swapped, the instruction set has no others */
__PXX_SSE_BIN(__m128, _mm_cmpeq_ps, "cmpeqps")
__PXX_SSE_BIN(__m128, _mm_cmpeq_ss, "cmpeqss")
__PXX_SSE_BIN(__m128, _mm_cmplt_ps, "cmpltps")
__PXX_SSE_BIN(__m128, _mm_cmplt_ss, "cmpltss")
__PXX_SSE_BIN(__m128, _mm_cmple_ps, "cmpleps")
__PXX_SSE_BIN(__m128, _mm_cmple_ss, "cmpless")
__PXX_SSE_BIN(__m128, _mm_cmpunord_ps, "cmpunordps")
__PXX_SSE_BIN(__m128, _mm_cmpunord_ss, "cmpunordss")
__PXX_SSE_BIN(__m128, _mm_cmpneq_ps, "cmpneqps")
__PXX_SSE_BIN(__m128, _mm_cmpneq_ss, "cmpneqss")
__PXX_SSE_BIN(__m128, _mm_cmpnlt_ps, "cmpnltps")
__PXX_SSE_BIN(__m128, _mm_cmpnlt_ss, "cmpnltss")
__PXX_SSE_BIN(__m128, _mm_cmpnle_ps, "cmpnleps")
__PXX_SSE_BIN(__m128, _mm_cmpnle_ss, "cmpnless")
__PXX_SSE_BIN(__m128, _mm_cmpord_ps, "cmpordps")
__PXX_SSE_BIN(__m128, _mm_cmpord_ss, "cmpordss")
static __inline__ __m128 _mm_cmpgt_ps(__m128 __a, __m128 __b) { return _mm_cmplt_ps(__b, __a); }
static __inline__ __m128 _mm_cmpgt_ss(__m128 __a, __m128 __b) { return _mm_move_ss(__a, _mm_cmplt_ss(__b, __a)); }
static __inline__ __m128 _mm_cmpge_ps(__m128 __a, __m128 __b) { return _mm_cmple_ps(__b, __a); }
static __inline__ __m128 _mm_cmpge_ss(__m128 __a, __m128 __b) { return _mm_move_ss(__a, _mm_cmple_ss(__b, __a)); }
static __inline__ __m128 _mm_cmpngt_ps(__m128 __a, __m128 __b) { return _mm_cmpnlt_ps(__b, __a); }
static __inline__ __m128 _mm_cmpngt_ss(__m128 __a, __m128 __b) { return _mm_move_ss(__a, _mm_cmpnlt_ss(__b, __a)); }
static __inline__ __m128 _mm_cmpnge_ps(__m128 __a, __m128 __b) { return _mm_cmpnle_ps(__b, __a); }
static __inline__ __m128 _mm_cmpnge_ss(__m128 __a, __m128 __b) { return _mm_move_ss(__a, _mm_cmpnle_ss(__b, __a)); }

/* the low lanes compared, 0 or 1 */
static __inline__ int _mm_comieq_ss(__m128 __a, __m128 __b) { return __PXX_S(__a)[0] == __PXX_S(__b)[0]; }
static __inline__ int _mm_ucomieq_ss(__m128 __a, __m128 __b) { return __PXX_S(__a)[0] == __PXX_S(__b)[0]; }
static __inline__ int _mm_comilt_ss(__m128 __a, __m128 __b) { return __PXX_S(__a)[0] < __PXX_S(__b)[0]; }
static __inline__ int _mm_ucomilt_ss(__m128 __a, __m128 __b) { return __PXX_S(__a)[0] < __PXX_S(__b)[0]; }
static __inline__ int _mm_comile_ss(__m128 __a, __m128 __b) { return __PXX_S(__a)[0] <= __PXX_S(__b)[0]; }
static __inline__ int _mm_ucomile_ss(__m128 __a, __m128 __b) { return __PXX_S(__a)[0] <= __PXX_S(__b)[0]; }
static __inline__ int _mm_comigt_ss(__m128 __a, __m128 __b) { return __PXX_S(__a)[0] > __PXX_S(__b)[0]; }
static __inline__ int _mm_ucomigt_ss(__m128 __a, __m128 __b) { return __PXX_S(__a)[0] > __PXX_S(__b)[0]; }
static __inline__ int _mm_comige_ss(__m128 __a, __m128 __b) { return __PXX_S(__a)[0] >= __PXX_S(__b)[0]; }
static __inline__ int _mm_ucomige_ss(__m128 __a, __m128 __b) { return __PXX_S(__a)[0] >= __PXX_S(__b)[0]; }
static __inline__ int _mm_comineq_ss(__m128 __a, __m128 __b) { return __PXX_S(__a)[0] != __PXX_S(__b)[0]; }
static __inline__ int _mm_ucomineq_ss(__m128 __a, __m128 __b) { return __PXX_S(__a)[0] != __PXX_S(__b)[0]; }

__PXX_SSE_UN(__m128, _mm_sqrt_ps, __m128, "sqrtps")
__PXX_SSE_UN(__m128, _mm_sqrt_ss, __m128, "sqrtss")
/* estimates, good to 12 bits; the processor decides the rest */
__PXX_SSE_UN(__m128, _mm_rcp_ps, __m128, "rcpps")
__PXX_SSE_UN(__m128, _mm_rcp_ss, __m128, "rcpss")
__PXX_SSE_UN(__m128, _mm_rsqrt_ps, __m128, "rsqrtps")
__PXX_SSE_UN(__m128, _mm_rsqrt_ss, __m128, "rsqrtss")
__PXX_SSE_BIN(__m128, _mm_movehl_ps, "movhlps")
__PXX_SSE_BIN(__m128, _mm_movelh_ps, "movlhps")

static __inline__ __m128 _mm_shuffle_ps(__m128 __a, __m128 __b, int __n)
{
    __m128 __r;
    ((int *)&__r)[0] = ((int *)&__a)[__n & 3]; ((int *)&__r)[1] = ((int *)&__a)[(__n >> 2) & 3];
    ((int *)&__r)[2] = ((int *)&__b)[(__n >> 4) & 3]; ((int *)&__r)[3] = ((int *)&__b)[(__n >> 6) & 3];
    return __r;
}
static __inline__ int _mm_movemask_ps(__m128 __a)
{
    unsigned *__p = (unsigned *)&__a;
    return (__p[0] >> 31) | (__p[1] >> 31) << 1 | (__p[2] >> 31) << 2 | (__p[3] >> 31) << 3;
}
#define _MM_TRANSPOSE4_PS(r0, r1, r2, r3) \
do { \
    __m128 __r0 = (r0), __r1 = (r1), __r2 = (r2), __r3 = (r3); \
    __m128 __t0 = _mm_unpacklo_ps(__r0, __r1), __t1 = _mm_unpacklo_ps(__r2, __r3); \
    __m128 __t2 = _mm_unpackhi_ps(__r0, __r1), __t3 = _mm_unpackhi_ps(__r2, __r3); \
    (r0) = _mm_movelh_ps(__t0, __t1); (r1) = _mm_movehl_ps(__t1, __t0); \
    (r2) = _mm_movelh_ps(__t2, __t3); (r3) = _mm_movehl_ps(__t3, __t2); \
} while (0)

static __inline__ float _mm_cvtss_f32(__m128 __a) { return __PXX_S(__a)[0]; }
__PXX_SSE_TOINT(int, _mm_cvtss_si32, __m128, "cvtss2si")
__PXX_SSE_TOINT(long long, _mm_cvtss_si64, __m128, "cvtss2si")
__PXX_SSE_TOINT(int, _mm_cvttss_si32, __m128, "cvttss2si")
__PXX_SSE_TOINT(long long, _mm_cvttss_si64, __m128, "cvttss2si")
static __inline__ __m128 _mm_cvtsi32_ss(__m128 __a, int __v) { __PXX_S(__a)[0] = __v; return __a; }
static __inline__ __m128 _mm_cvtsi64_ss(__m128 __a, long long __v) { __PXX_S(__a)[0] = __v; return __a; }
#define _mm_cvt_ss2si _mm_cvtss_si32
#define _mm_cvtt_ss2si _mm_cvttss_si32
#define _mm_cvt_si2ss _mm_cvtsi32_ss
#define _mm_cvtss_si64x _mm_cvtss_si64
#define _mm_cvttss_si64x _mm_cvttss_si64
#define _mm_cvtsi64x_ss _mm_cvtsi64_ss

/* the SSE control and status register */
static __inline__ unsigned int _mm_getcsr(void)
{
    unsigned int __v;
    __asm__ __volatile__("stmxcsr %0" : "=m"(__v));
    return __v;
}
static __inline__ void _mm_setcsr(unsigned int __v) { __asm__ __volatile__("ldmxcsr %0" : : "m"(__v)); }
#define _MM_EXCEPT_MASK 0x003f
#define _MM_EXCEPT_INVALID 0x0001
#define _MM_EXCEPT_DENORM 0x0002
#define _MM_EXCEPT_DIV_ZERO 0x0004
#define _MM_EXCEPT_OVERFLOW 0x0008
#define _MM_EXCEPT_UNDERFLOW 0x0010
#define _MM_EXCEPT_INEXACT 0x0020
#define _MM_MASK_MASK 0x1f80
#define _MM_MASK_INVALID 0x0080
#define _MM_MASK_DENORM 0x0100
#define _MM_MASK_DIV_ZERO 0x0200
#define _MM_MASK_OVERFLOW 0x0400
#define _MM_MASK_UNDERFLOW 0x0800
#define _MM_MASK_INEXACT 0x1000
#define _MM_ROUND_MASK 0x6000
#define _MM_ROUND_NEAREST 0x0000
#define _MM_ROUND_DOWN 0x2000
#define _MM_ROUND_UP 0x4000
#define _MM_ROUND_TOWARD_ZERO 0x6000
#define _MM_FLUSH_ZERO_MASK 0x8000
#define _MM_FLUSH_ZERO_ON 0x8000
#define _MM_FLUSH_ZERO_OFF 0x0000
#define _MM_GET_EXCEPTION_STATE() (_mm_getcsr() & _MM_EXCEPT_MASK)
#define _MM_GET_EXCEPTION_MASK() (_mm_getcsr() & _MM_MASK_MASK)
#define _MM_GET_ROUNDING_MODE() (_mm_getcsr() & _MM_ROUND_MASK)
#define _MM_GET_FLUSH_ZERO_MODE() (_mm_getcsr() & _MM_FLUSH_ZERO_MASK)
#define _MM_SET_EXCEPTION_STATE(v) _mm_setcsr((_mm_getcsr() & ~_MM_EXCEPT_MASK) | (v))
#define _MM_SET_EXCEPTION_MASK(v) _mm_setcsr((_mm_getcsr() & ~_MM_MASK_MASK) | (v))
#define _MM_SET_ROUNDING_MODE(v) _mm_setcsr((_mm_getcsr() & ~_MM_ROUND_MASK) | (v))
#define _MM_SET_FLUSH_ZERO_MODE(v) _mm_setcsr((_mm_getcsr() & ~_MM_FLUSH_ZERO_MASK) | (v))

/* gcc's and clang's do this too, and pixman's tests rely on it */
#include <emmintrin.h>

#endif
