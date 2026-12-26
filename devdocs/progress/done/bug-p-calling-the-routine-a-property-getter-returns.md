---
summary: "L[0](x), L a list of events or functions whose Items has a getter function: the call was dropped as a statement, silently, and refused in an expression"
type: bug
prio: 85
track: P
---

# L[0](x), L a list of events or functions whose Items has a getter function: the call was dropped as a statement, silently, and refused in an expression

**Status: fixed 2026-12-25 (dupwt).** CallsReturnedRoutine looked for a closing parenthesis; a getter call ends in a bracket or the name of the property.
