---
summary: "Math came to call Random without naming its unit, so a program that only says Sin or Pi was refused"
type: bug
prio: 80
track: P
---

# Math came to call Random without naming its unit, so a program that only says Sin or Pi was refused

**Status: fixed 2026-12-24 (dupwt).** Regressed in 77a5b885fa, reported by pxx2 from test-aarch64. Math now uses builtin. test_math_loaded_without_uses.
