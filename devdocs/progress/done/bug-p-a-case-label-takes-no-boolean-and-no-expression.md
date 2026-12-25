---
summary: "case b of True: ... was refused: expected case label"
type: bug
prio: 75
track: P
---

# case b of True: ... was refused: expected case label

**Status: fixed 2026-12-25 (dupwt).** Labels had a grammar of their own: a literal, a constant, five intrinsics, a
cast. Anything longer than one token goes to ConstEval now.
