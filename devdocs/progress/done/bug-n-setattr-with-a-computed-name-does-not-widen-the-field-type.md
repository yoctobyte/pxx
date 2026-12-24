---
slug: bug-n-setattr-with-a-computed-name-does-not-widen-the-field-type
title: "setattr with a computed name cannot store a value the field's compiled type does not hold"
track: N
type: bug
prio: 30
status: done
owner: ""
created: 2026-12-23
found-by: pxx-nilpy
tags: [nilpy, setattr, typing]
blocked-by: []
summary: "`self.a = 7` compiles `a` as an int. `setattr(o, n, 1.5)` with a computed n then raises TypeError, where CPython stores 1.5; and an int stored into a float field reads back as 3.0, not 3. Until batch 7 the value went to the dynamic side store, so getattr(o, n) saw it and o.a silently kept the old value. A program with a computed-name setattr would need its possible receiver fields to be Variants."
---

Repro:

    class M:
        def __init__(self):
            self.a = 7
    def put(o, n, v):
        setattr(o, n, v)
    m = M()
    put(m, "a", 1.5)
    print(m.a)      # CPython: 1.5; pxx: TypeError

## Fixed

PENDING-COMMIT: a token pass (PySubOpenFields) names the classes a computed
`setattr` or `o.__dict__.update(..)` can reach, and their fields are Variants:
on `self` the class around it with its bases and subclasses, else every class
of the same module. A computed setattr in ANOTHER module on an object of this
one still raises the TypeError, on purpose: one call in a library must not box
the fields of every program. Test: `test_nilpy_setattr_computed_name_any_kind`.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
