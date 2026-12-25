---
slug: bug-n-a-set-method-s-result-thrown-away-leaks
title: s.union(x) as a statement of its own leaks the new set
track: N
type: bug
prio: 10
status: done
owner:
created: 2026-12-24
found-by: pxx nilpy
tags: [nilpy, arc]
blocked-by:
summary: The result of union, intersection, difference and symmetric_difference is not released when nothing takes it.
---

    def work(a):
        s = {1, 5}
        s.union({3})        # one TPyList lost per call
    for i in range(5000): work([i])

`t = s.union({3})`, `len(s.union({3}))` and a loop over it are fine, and so are
`s.copy()` and `s | {3}` as statements. Only code that does nothing useful
leaks, hence the priority.

## Log
- 2026-12-25 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
