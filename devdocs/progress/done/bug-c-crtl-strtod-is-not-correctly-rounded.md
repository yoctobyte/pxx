---
track: C
type: bug
prio: 50
status: done
found: 2026-12-23
found-by: claude-dupwt
summary: "crtl strtod (\"1.7976931348623157e308\") was 3 ulp low, digits past the 19th were dropped, and strtof rounded twice. All targets."
---

# crtl strtod is not correctly rounded

strtod read at most 19 digits and scaled by steps of 1e22 in double, so large
and small exponents drifted by a few ulp; strtof rounded that double again.

Fixed: one reader (__crtl_strtofp, lib/crtl/src/stdlib.c) for strtof, strtod
and strtold, in exact integer arithmetic, with one rounding to the type's own
width. Short inputs keep the exact one-operation path. ERANGE is set on
underflow too, as glibc does. scanf reads each type with its own function.

Tests: c_crtl_strtod_rounding (also run by hand on i386, aarch64, arm32 and
riscv32), c_crtl_long_double_text.
