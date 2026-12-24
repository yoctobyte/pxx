---
slug: bug-n-a-property-assigned-in-init-reads-zero-through-an-untyped-receiver
title: "a property assigned in __init__ reads 0 through an untyped receiver"
track: N
type: bug
prio: 80
status: done
owner: ""
created: 2026-12-24
found-by: pxx nilpy
tags: [nilpy, classes, silent]
blocked-by: []
summary: "`self.x = x` in `__init__` beside `@x.setter` also declared a field x. `objs[0].x`, getattr and vars() read that field, which nothing fills: 0, silently; `objs[0].x = 5` wrote it and skipped the setter."
---

Repro:

    class A:
        def __init__(self, x): self.x = x
        @property
        def x(self): return self._x
        @x.setter
        def x(self, v): self._x = v
    q = [A(3)]
    print(q[0].x)       # CPython: 3; pxx: 0

## Fixed

PENDING-COMMIT: PyStoreIsOfProperty keeps such a store from declaring a field,
for `@x.setter` and `x = property(..)`, own or inherited. Test:
`test_nilpy_property_stored_in_init_read_untyped`.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
