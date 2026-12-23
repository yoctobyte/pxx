---
track: C
type: bug
prio: 50
status: done
found: 2026-12-23
found-by: claude-dupwt
summary: "`16777217 + 0.5f` was 16777217.5 where C has 16777216: the integer operand of a float operation was not converted to float first. All targets."
---

# An integer meeting a float is not converted to float

C 6.3.1.8 converts the integer operand to `float`, then operates. pxx left the
integer its full value, so `i + 0.5f`, `f * u` and `i == (float) i` gave other
answers than gcc for integers past 2^24. Constant tables had the same fault,
and also rounded `1.1f * 3` only once, at the store.

Fixed: CMakeBinop narrows a 32-bit or wider integer operand
(CIntNeedsFloatRounding); the constant folder tracks float-ness (CFoldIsF).

Found by the random programs written for long double. Test:
c_float_meets_integer (also run by hand on i386, aarch64, arm32, riscv32).
