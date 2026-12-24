---
slug: bug-n-an-instance-value-is-ignored-when-a-subclass-redefines-the-class-attribute
title: "an instance value is ignored when a subclass redefines the class attribute"
track: N
type: bug
prio: 50
status: backlog
owner: "pxx nilpy"
created: 2026-12-24
found-by: pxx nilpy
tags: [nilpy, class-attribute, silent]
blocked-by: []
summary: "`class P: LIMIT = 3`, `class Q(P): LIMIT = 9`; after `p.LIMIT = 0` a method of P still reads 3 through `self.LIMIT`. Without the subclass it reads 0. Silent wrong value."
---

# Repro

```python
class P:
    LIMIT = 3
    def __init__(self, a): self.a = a
    def big(self): return self.a > self.LIMIT
class Q(P):
    LIMIT = 9
p = P(1)
p.LIMIT = 0
print(p.big())      # CPython True, NilPy False
```
