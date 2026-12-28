---
summary: "Pred of a Byte 0 was -1"
type: bug
prio: 45
track: P
---

# Pred of a Byte 0 was -1

**Status: fixed 2026-12-28 (dupwt).** WriteLn(Pred(b)) printed 18446744073709551615, i := Succ(b) stored 256. The answer now has the type of the operand.
