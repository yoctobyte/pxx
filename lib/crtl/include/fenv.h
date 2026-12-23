/* SPDX-License-Identifier: MPL-2.0 */
/* C99 fenv — rounding-mode control only (no exception flags/traps).
   glibc x86 FE_* encoding; the compiler emits __pxx_fesetround/__pxx_fegetround
   as machine stubs: x86-64 MXCSR, i386 MXCSR + x87, aarch64 FPCR, arm32
   FPSCR. riscv32 is softfloat and refuses (nonzero) any mode but nearest;
   xtensa still accepts-and-ignores. */
#ifndef _PXX_FENV_H
#define _PXX_FENV_H

#define FE_TONEAREST  0
#define FE_DOWNWARD   0x400
#define FE_UPWARD     0x800
#define FE_TOWARDZERO 0xc00

/* The exception flags, x86-64 only: pxx does its float arithmetic in SSE,
   so the flags are MXCSR's six sticky bits, whose positions are exactly
   glibc's FE_* values. Elsewhere they stay undefined, which C99 allows and
   which tells a program the functions are not there (libgcc's libbid
   tests FE_INEXACT and friends; feature-nodisx-gcc-4-7-4-built-by-pxx). */
#if defined(__x86_64__)
#define FE_INVALID    0x01
#define FE_DIVBYZERO  0x04
#define FE_OVERFLOW   0x08
#define FE_UNDERFLOW  0x10
#define FE_INEXACT    0x20
#define FE_ALL_EXCEPT 0x3d
typedef unsigned short fexcept_t;
int feclearexcept(int excepts);
int fetestexcept(int excepts);
int feraiseexcept(int excepts);
int fegetexceptflag(fexcept_t *flagp, int excepts);
int fesetexceptflag(const fexcept_t *flagp, int excepts);
#endif

extern int __pxx_fesetround(int mode);
extern int __pxx_fegetround(void);

#define fesetround(m) __pxx_fesetround(m)
#define fegetround()  __pxx_fegetround()

#endif
