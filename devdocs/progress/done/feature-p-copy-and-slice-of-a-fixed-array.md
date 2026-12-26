---
summary: "Slice(a, n) was an undefined variable"
type: bug
prio: 55
track: P
---

# Slice(a, n) was an undefined variable

**Status: fixed 2026-12-25 (dupwt).** Slice is a Copy of the first n elements, so a var parameter cannot take one. Copy accepts a fixed array as well, which fpc refuses.
