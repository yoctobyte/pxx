---
summary: "a := b on a record named and shaped like TToken or TSymbol took no reference to its strings"
type: bug
prio: 95
track: P
---

# a := b on a record named and shaped like TToken or TSymbol took no reference to its strings

**Status: fixed 2026-12-27 (dupwt).** The compiler has 14 records of its own and gave a declared one of the same name
and shape their id, whose copy is a plain move. A string freed too early was
then reused: wrong text, no message. A declared record has its own id now.
