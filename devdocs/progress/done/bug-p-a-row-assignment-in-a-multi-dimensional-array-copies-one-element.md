---
summary: "`m[0] := m[1]` on a 2-D array copied one element"
type: bug
prio: 80
track: P
---

# `m[0] := m[1]` on a 2-D array copied one element

**Status: fixed 2026-12-25 (dupwt).** A row (AN_INDEX with fewer subscripts than dimensions) as the target of an assignment fell to the scalar store. It takes the whole-array path now, managed elements counted. Silent wrong value, any element type.
