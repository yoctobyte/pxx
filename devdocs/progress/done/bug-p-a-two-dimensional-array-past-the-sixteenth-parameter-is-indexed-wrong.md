---
summary: "a two-dimensional array parameter past the sixteenth was indexed wrong"
type: bug
prio: 60
track: P
---

# a two-dimensional array parameter past the sixteenth was indexed wrong

**Status: fixed 2026-12-24 (dupwt).** pDimLo and pDimSpan in the parameter parser still had 96 entries (16
parameters of 6 dimensions) while MAX_PROC_PARAMS is 160; later parameters wrote
past them. They are sized from the constants now. The tests of the limit itself
expected 72 and were red: they use 160 and 161 now.
