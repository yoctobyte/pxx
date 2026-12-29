---
summary: "`2[a]`, `c[hex]` and `1["abc"]` did not compile"
type: bug
prio: 45
track: C
---

# `2[a]`, `c[hex]` and `1["abc"]` did not compile

**Status: done 2026-12-29 (dupwt).** The operands are swapped when only the index is a pointer or an array.
