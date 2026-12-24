---
summary: "for-in over a set value chose between the built-in loop and `operator enumerator` differently from fpc"
type: bug
prio: 35
track: P
---

# for-in over a set value chose between the built-in loop and `operator enumerator` differently from fpc

**Status: fixed 2026-12-24 (dupwt).** Every set value (variable, expression, call, literal) is ranked the same way
now, by the loop variable's type; enum and subrange variables keep the built-in
loop. Fifteen forms compared with fpc.
