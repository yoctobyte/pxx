---
summary: "sizeof of an expression of type __int128 was 4"
type: bug
prio: 45
track: C
---

# sizeof of an expression of type __int128 was 4

**Status: done 2026-12-28 (dupwt).** `sizeof(w + 1)`, `sizeof(-w)`: only a variable by itself was sized right.
