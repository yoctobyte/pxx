---
prio: 15
type: bug
status: backlog
---

# C: `_Generic` on a call through a function pointer that returns `T **` finds no association

`long long **(*f)(void); _Generic(f(), long long **: 1, default: 0)` is 0, gcc
says 1. The signature of a function pointer (CParseFnSigGroup) stores the kind
of what the result points at, not the number of levels; a named function has
them (ProcRetPtrDepth, ProcRetPtrBaseTk). They would have to be part of the
signature's key too.
