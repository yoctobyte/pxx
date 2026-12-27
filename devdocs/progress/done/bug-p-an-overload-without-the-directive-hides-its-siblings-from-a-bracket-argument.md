---
summary: "Fail(fmt, [s]) with Fail(msg) declared first and no overload directive: set item must be one character"
type: bug
prio: 65
track: P
---

# Fail(fmt, [s]) with Fail(msg) declared first and no overload directive: set item must be one character

**Status: fixed 2026-12-25 (dupwt).** BracketSlotOwner ranks the overloads by arity and elements, as a method call does.
