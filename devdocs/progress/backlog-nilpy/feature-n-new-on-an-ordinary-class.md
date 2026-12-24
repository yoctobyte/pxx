---
slug: feature-n-new-on-an-ordinary-class
title: "__new__ on an ordinary class"
track: N
type: feature
prio: 45
status: backlog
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
