---
slug: bug-cpp17-deleted-function-selected-silently
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-10
owner: pxx
summary: overload resolution could select a `= delete` function without an error; it then failed to link (std::__get_helper)
status: done
---

# A deleted function selected without an error

[dcl.fct.def.delete]/2: CxsResolveOrDie now reports a call to a deleted
function; in a SFINAE probe that is a substitution failure. Found via
pxx2's pair_tuple link failure (the SFINAE half was frank's ecf63ecc12).

Row: cpp17/deleted_functions.
