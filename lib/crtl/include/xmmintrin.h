/* SPDX-License-Identifier: Zlib */
/* <xmmintrin.h>: the part of SSE that integer code includes it for, written
   for pxx from the Intel Intrinsics Guide: _MM_SHUFFLE, the __m128 type,
   the prefetch hints, sfence. No float arithmetic intrinsics yet. The
   types are GNU vector types, as in <emmintrin.h>.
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

/* gcc's and clang's do this too, and pixman's tests rely on it */
#include <emmintrin.h>

#endif
