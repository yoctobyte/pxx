---
slug: bug-n-setattr-with-a-computed-name-does-not-widen-the-field-type
title: "setattr with a computed name cannot store a value the field's compiled type does not hold"
track: N
type: bug
prio: 30
status: backlog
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
