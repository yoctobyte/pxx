---
summary: "`int (*p)[m]` with a run-time m, `a + 1`, `p++` and the sub-arrays of a 3-D run-time array were refused"
type: feature
prio: 40
track: C
---

# `int (*p)[m]` with a run-time m, `a + 1`, `p++` and the sub-arrays of a 3-D run-time array were refused

**Status: done 2026-12-29 (dupwt).** A pointer into such an array is a variable whose symbol holds the bounds; an expression of one is assigned to a hidden one first (CVlaTemp). Not done: a pointer to a variable-length typedef.
