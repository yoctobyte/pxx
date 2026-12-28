---
summary: "FloatToStr(123456789012345678) printed ten digits"
type: bug
prio: 30
track: P
---

# FloatToStr(123456789012345678) printed ten digits

**Status: fixed 2026-12-28 (dupwt).** The integer took the Single overload; there is one for Int64 now.
