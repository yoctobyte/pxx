---
summary: "T a[n][m] with run-time bounds, as a parameter and as a local"
type: feature
prio: 50
track: C
---

# T a[n][m] with run-time bounds, as a parameter and as a local

**Status: done 2026-12-28 (dupwt).** As a parameter it compiled and crashed: only literal bounds were kept, so `a` was a plain T* and `a[i][j]` loaded a pointer. The bounds behind the first now go into hidden locals, read once at the function entry or at the declaration (SymCVla, CVlaRank, CVlaDim); a subscript multiplies by them, a row is an address that steps by an element, sizeof multiplies them. Refused with a message: pointer arithmetic on the array itself (`a + 1`), a sub-array of two or more dimensions, `int (*p)[m]`.
