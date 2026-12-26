---
slug: feature-n-getattribute-is-asked-for-every-attribute
title: "__getattribute__ of a class is asked for every attribute"
track: N
type: feature
prio: 15
status: backlog
owner: ""
created: 2026-12-26
found-by: pxx nilpy
tags: [nilpy]
blocked-by: []
summary: "A class with __getattribute__ compiles with a warning, and the method is never called."
---

    class A:
        def __getattribute__(self, n):
            if n.startswith("x_"): return n
            return super().__getattribute__(n)
    print(A().x_a)          # CPython: x_a

A field read is a load at a fixed offset and a method call goes to a known
routine, so nothing asks the method. The compiler warns since batch 100.
`object.__getattribute__(self, n)` in such a method does not compile either.

A way: when a class of the program has the method, reads of an attribute on a
receiver that may be one of its objects become `pyobj_getattribute(o, "n")`.
