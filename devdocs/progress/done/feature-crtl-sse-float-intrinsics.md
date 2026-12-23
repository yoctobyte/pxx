---
prio: 40
type: feature
status: done
track: C
---

# crtl: the float and double intrinsics of SSE, SSE2 and SSE3

<xmmintrin.h> and <emmintrin.h> had only the integer half, so `_mm_add_ps`
was an undeclared function. Added 2026-12-23: about 280 names, among them
arithmetic, compares, shuffles, conversions, loads and stores, the control
register macros, _MM_TRANSPOSE4_PS, SSE3's horizontal operations, SSSE3's
psign and phsub, and SSE2's shifts by a register count.

The inline assembler and the gas front end learned the 13 float instructions
they lacked (haddps, movddup, rcpps and so on); 296 operand forms of the float
set give the same bytes as gas.

Test: c_crtl_sse_float_intrinsics, the same as gcc 15 at -O0 and -O2, with
infinities, NaNs, denormals and the four rounding modes.

Not done: the __m64 (MMX) operations; i386, where pxx's inline asm has no "=m"
output, so none of these headers compile there (as before); speed: apart from
the arithmetic operators each one is a load, the instruction and a store.
