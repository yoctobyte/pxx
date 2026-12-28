---
summary: "R+ did not check arguments, Exit(x), results of a subrange type and the bounds of a for loop"
type: bug
prio: 60
track: P
---

# R+ did not check arguments, Exit(x), results of a subrange type and the bounds of a for loop

**Status: done 2026-12-28 (dupwt).** Only assignments and indices were checked. An argument is checked against its parameter (ProcParamSubAi keeps a subrange), also through a procedural variable, a virtual method and a property; a call with an argument to check is not inlined. Both bounds of a for loop have to fit the counter even when the loop does not run, as in fpc. The runtime units (builtin, builtinheap, textfile) are left out.
