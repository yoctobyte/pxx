/* SPDX-License-Identifier: Zlib */
/* <mmintrin.h>: the MMX type, written for pxx. pxx's code never uses the MMX
   registers, so __m64 is an 8-byte union and _mm_empty has nothing to clear.
   The MMX arithmetic intrinsics are not here (pixman's pixman-mmx.c needs them;
   build it with -Dmmx=disabled). feature-c-x86-simd-intrinsics-for-pixman */
#ifndef PXX_CRTL_MMINTRIN_H
#define PXX_CRTL_MMINTRIN_H 1

typedef union {
    long long __q;
    int __d[2];
    short __w[4];
    signed char __b[8];
    unsigned char __ub[8];
} __attribute__((aligned(8))) __m64;

static __inline__ void _mm_empty(void) { }

#endif
