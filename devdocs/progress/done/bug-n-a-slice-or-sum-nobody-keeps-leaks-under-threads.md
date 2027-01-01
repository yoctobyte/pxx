---
prio: 20
type: bug
track: N
status: done
---
# A slice or a sum that nobody keeps leaks under --threadsafe

`l[0:1]`, `l + [3]`, `(1, 2) + (3,)` and `l * 2` as statements, and
`if l[0:1]:`, leave their list allocated in a program built with
`--threadsafe` (some 140 bytes each, 20,000 rounds). A result that is
assigned, passed or looped over is freed, and nothing leaks without threads.

`pylist_slice` and `pylist_concat` build a local `r` and return it. The
analysis (`ResultExprIsFresh`, pasparser_proc.inc) reads `r` as let out,
because the methods called on it hand `Self` to `PyListEnter` in that mode.
`copy`, `|`, `items` and the like had the same leak for another reason, fixed
on 2026-12-30 (a call to the routine itself no longer counts as borrowed).

# FIXED 2027-01-01

Test: nothing_left_behind_under_threads. commit PENDING-COMMIT.

## Log
- 2027-01-01 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
