---
slug: bug-n-an-override-that-adds-star-args-crashes-through-its-base-class
track: N
prio: 65
type: bug
status: new
owner: ""
created: 2026-12-23
tags: [nilpy]
blocked-by: []
summary: "`class Q(P)` overriding `m(self, p, q=1)` with `m(self, p, q=1, *rest, **kw)`: called through a receiver typed P the caller passes P's arguments and Q.m reads two that were never passed. SIGSEGV. Measured 2026-12-23 on 3af01babba."
---

# An override that adds *args or **kwargs crashes through its base class

```python
class P:
    def m(self, p, q=1):
        return p, q
class Q(P):
    def m(self, p, q=1, *rest, **kw):
        return p, q, rest, sorted(kw.items())
def go(x: P):
    return x.m(2, 1)
print(go(Q()))     # SIGSEGV; CPython (2, 1, (), [])
```

Check an override that adds a defaulted parameter as well: the same gap, if
PyOverrideAwareDefault does not cover it.
