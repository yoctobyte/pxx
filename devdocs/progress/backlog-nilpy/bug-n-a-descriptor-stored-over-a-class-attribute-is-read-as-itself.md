---
slug: bug-n-a-descriptor-stored-over-a-class-attribute-is-read-as-itself
title: "A descriptor that setattr puts over a class attribute of the class body is read as itself"
track: N
type: bug
prio: 20
status: backlog
owner: ""
created: 2027-01-01
found-by: pxx nilpy
tags: [nilpy, classes, descriptors]
blocked-by: []
summary: "`x = 1` in the class body, then `setattr(B, 'x', D())` with D a class with __get__: `b.x` gives the D object, not what its __get__ answers."
---

```python
class D:
    def __get__(self, o, t=None): return 42
class B:
    x = 1
setattr(B, "x", D())
print(B().x)        # CPython: 42      pxx: <__main__.D object at 0x..>
```

Without `x = 1` in the body it works: the attribute is then looked up at run
time, which asks `__get__`. With it, the read goes straight to the slot of the
class. Since PySubSetattrLit the store is `B.x = D()`.
