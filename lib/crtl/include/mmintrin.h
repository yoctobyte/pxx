/* SPDX-License-Identifier: Zlib */
/* <mmintrin.h>: the MMX type, written for pxx. pxx's code never uses the MMX
   registers, so __m64 is an 8-byte GNU vector and _mm_empty has nothing to clear.
   The MMX arithmetic intrinsics are not here (pixman's pixman-mmx.c needs them;
   build it with -Dmmx=disabled). feature-c-x86-simd-intrinsics-for-pixman */
#ifndef PXX_CRTL_MMINTRIN_H
#define PXX_CRTL_MMINTRIN_H 1

typedef int __m64 __attribute__((__pxx_vector_size__(8)));

static __inline__ void _mm_empty(void) { }

#endif
