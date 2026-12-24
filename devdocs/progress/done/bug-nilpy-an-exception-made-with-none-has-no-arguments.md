---
track: N
prio: 10
type: bug
blocked-by: []
summary: "`ValueError(None)` has args `()` and str ''; CPython has `(None,)` and 'None'. BaseException.Create cannot tell None from an omitted argument."
status: done
---

# An exception made with None has no arguments

`BaseException.Create(const m: Variant)` in pylib reads an empty variant as "no
argument", because the frontend fills an omitted variant slot with None. A
no-argument constructor beside it, or a marker value for "omitted", would tell
them apart, on all three routes: `ValueError(None)`, `def f(x): ValueError(x)`
and a class held in a variable. KeyError.Create does the same.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
