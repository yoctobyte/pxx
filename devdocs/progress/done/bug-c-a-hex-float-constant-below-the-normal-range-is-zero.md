---
summary: "0x1p-1060 read as 0"
type: bug
prio: 45
track: C
---

# 0x1p-1060 read as 0

**Status: done 2026-12-29 (dupwt).** Subnormal hex constants were flushed. They are rounded to nearest, ties to even, as gcc does.
