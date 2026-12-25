---
summary: "r := TR.Make(1) above the body of TR.Make decremented a random word of memory"
type: bug
prio: 95
track: P
---

# r := TR.Make(1) above the body of TR.Make decremented a random word of memory

**Status: fixed 2026-12-25 (dupwt).** ParseRecordMethodDecl did not record the record its result is, so the
caller did not clear its temporary, and the method released what was there.
Operators are compiled first, so any operator calling a method was open to it.
The declaration now uses ParseFuncReturnTypeShape, as classes do: arrays, sets
and procedural types as results were lost as well.
