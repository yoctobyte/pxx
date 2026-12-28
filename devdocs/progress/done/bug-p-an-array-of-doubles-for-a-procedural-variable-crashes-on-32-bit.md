---
summary: "On 32-bit targets an array of Double or Int64 given to a virtual method or a procedural variable was pushed as two words"
type: bug
prio: 85
track: P
---

# On 32-bit targets an array of Double or Int64 given to a virtual method or a procedural variable was pushed as two words

**Status: done 2026-12-28 (dupwt).** Arg32Class took the kind of the ELEMENT for the argument when the parameter is an array, and the callee expects one address. IRArgTk tags such an argument as an address too.
