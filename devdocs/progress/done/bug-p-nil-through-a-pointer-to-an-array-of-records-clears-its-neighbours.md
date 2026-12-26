---
summary: "p^ := nil with p a pointer to a dynamic array of records wrote a whole zero record over the variable and what follows it, and never released the array"
type: bug
prio: 90
track: P
---

# p^ := nil with p a pointer to a dynamic array of records wrote a whole zero record over the variable and what follows it, and never released the array

**Status: fixed 2026-12-25 (dupwt).** The destination counted as one record. The slot holds one handle: NodeDynDepth decides, for interfaces and p^ := Default(T) as well.
