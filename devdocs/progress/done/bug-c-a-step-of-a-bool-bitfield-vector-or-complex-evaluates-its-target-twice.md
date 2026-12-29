---
summary: "`next()->flag++` of a _Bool or bitfield, and `v[i++] += w` of a vector, evaluated the target twice"
type: bug
prio: 60
track: C
---

# `next()->flag++` of a _Bool or bitfield, and `v[i++] += w` of a vector, evaluated the target twice

**Status: done 2026-12-29 (dupwt).** The rewrite to `x = x + 1` names the target twice. When naming it has side effects its address goes into a hidden pointer first (CLvalueOnce).
