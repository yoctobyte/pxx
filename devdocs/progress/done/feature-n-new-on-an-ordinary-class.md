---
slug: feature-n-new-on-an-ordinary-class
title: "__new__ on an ordinary class"
track: N
type: feature
prio: 45
status: done
owner: ""
created: 2026-12-24
found-by: pxx nilpy
tags: [nilpy, classes]
blocked-by: []
summary: "`def __new__(cls, *a)` with `super().__new__(cls)` is refused outside subclasses of tuple and the like; the singleton idiom needs it. `A.__new__(A)` too."
---

    class S:
        _i = None
        def __new__(cls, *a):
            if cls._i is None: cls._i = super().__new__(cls)
            return cls._i
        def __init__(self, v): self.v = v

What it takes: an allocation of an instance of a class held as a value without
running `__init__` (with the class attributes the constructor copies in), and
every construction of such a class, also through a class value, going through
`__new__` and then `__init__` when the answer is an instance of the class.

## Fixed

2026-12-24, commit PENDING-COMMIT. PySubNew (compiler/pysub.inc): `__new__`
becomes a static method, and a class that has one is constructed through its
value. Test: test_nilpy_dunder_new_defined.

Left: `super().__new__(cls)` where the base with a `__new__` is in another
module, and a class over int or str.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
