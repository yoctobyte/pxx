---
summary: "w := v + v with an operator over a fixed array stored one register of the result; v * 3 could run the operator of another array type"
type: bug
prio: 80
track: P
---

# w := v + v with an operator over a fixed array stored one register of the result; v * 3 could run the operator of another array type

**Status: fixed 2026-12-25 (dupwt).** The parser makes such an operator a call (MakeOpCall); FindArrayOp chooses by the array type, not by the kind of its element.
