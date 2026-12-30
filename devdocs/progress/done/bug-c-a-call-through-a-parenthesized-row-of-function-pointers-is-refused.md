---
prio: 50
type: bug
status: done
---

# C: a call through a parenthesized row of a function-pointer table was refused

Fixed 2026-12-30; also in pin v457. `(ops[1])[0](5, 2)` is built as
`*(row + i)` now, which CNodeProcSig had no arm for: "a call through an
expression whose function type pxx cannot determine". The row
c_fnptr_2d_paren_call was red with it.
