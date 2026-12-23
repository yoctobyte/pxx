---
slug: bug-n-a-nonlocal-write-is-lost-when-the-owner-also-augments-the-name
track: N
prio: 60
type: bug
status: new
owner: ""
created: 2026-12-23
tags: [nilpy, silent]
blocked-by: []
summary: "A nested def's `nonlocal k; k += d` is not seen by the enclosing def when that def itself has `k += f()` later: k reads 1 where CPython reads 3. Silent. Correct without the owner's augmented store. Measured 2026-12-23 on bff732d31a and before."
---

# A nonlocal write is lost when the owner also augments the name

```python
def cell():
    k = 1
    def inc(d):
        nonlocal k
        k += d
        return k
    a = inc(2)
    b = k                # 1; CPython 3
    k += inc(5)          # drop this line and b is right
    return a, b, k
print(cell())
```

The same def with `k = k + d` inside and no `k += ...` outside is right.
