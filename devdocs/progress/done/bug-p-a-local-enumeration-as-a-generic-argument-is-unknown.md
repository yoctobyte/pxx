---
summary: "A type declared in a routine could not be a generic argument if it was an enumeration, or came behind `string`"
type: bug
prio: 50
track: P
---

# A type declared in a routine could not be a generic argument if it was an enumeration, or came behind `string`

**Status: fixed 2026-12-27 (dupwt).** `TDictionary<string, TLocal>`: unknown type. The type is lifted out of the routine, an enumeration as a scoped one with its names as constants in the routine.
