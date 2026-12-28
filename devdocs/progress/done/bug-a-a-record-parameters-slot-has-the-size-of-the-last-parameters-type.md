---
summary: "A record parameter got a slot of the size of the last parameter type"
type: bug
prio: 75
track: P
---

# A record parameter got a slot of the size of the last parameter type

**Status: fixed 2026-12-28 (dupwt).** AllocParam sizes a slot with LastTypeRecId, which held the type of the LAST parameter. On 32-bit targets a method pointer before a TObject got 4 bytes and overwrote Self: a crash. Each parameter now sets its own type first.
