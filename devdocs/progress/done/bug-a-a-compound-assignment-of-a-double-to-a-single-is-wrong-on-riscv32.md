---
summary: "riscv32: `s += 0.25` on a Single gave 0.000"
type: bug
prio: 75
track: C
---

# riscv32: `s += 0.25` on a Single gave 0.000

**Status: done 2026-12-29 (dupwt).** The sum was typed Single with a Double operand, and a target with native single arithmetic took one word of it. It is computed at the depth of the operand and rounded by the store, as `s := s + 0.25`.
