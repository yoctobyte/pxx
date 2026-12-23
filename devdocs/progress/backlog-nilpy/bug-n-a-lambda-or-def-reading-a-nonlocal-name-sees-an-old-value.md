---
slug: bug-n-a-lambda-or-def-reading-a-nonlocal-name-sees-an-old-value
track: N
prio: 60
type: bug
status: new
owner: ""
created: 2026-12-23
tags: [nilpy, silent]
blocked-by: []
summary: "Two function values passed to one call, `ap(inc, lambda q: q + k)`: inc writes k through nonlocal, the lambda still reads the value from when it was made. A def that only reads k is right or wrong the same way (see the repro). Silent. Measured 2026-12-23, old."
---

# A lambda reading a nonlocal name sees an old value

```python
def ap(f, h):
    f(1)
    return h(1)
def cl():
    k = 1
    def inc(a):
        nonlocal k
        k += a
        return k
    return ap(inc, lambda q: q + k), k
print(cl())     # (2, 2); CPython (3, 2)
```

A lambda captures by value. When the name is a frame cell (SymCellPtr) the
lambda has to capture the cell, as a reading def does.
