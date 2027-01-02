---
summary: "C: <fenv.h> has FE_ALL_EXCEPT, feclearexcept, fetestexcept only on x86-64; an integer imaginary constant (`2i`) is refused"
type: feature
prio: 20
track: C
status: open
---
# fenv flags off x86-64, integer imaginary constants

Both loud. aarch64 has the flags in FPSR, i386 in MXCSR and the x87 status word. `2i` is a GNU `_Complex int`; taking it
as `2.0i` would do for every use seen.
