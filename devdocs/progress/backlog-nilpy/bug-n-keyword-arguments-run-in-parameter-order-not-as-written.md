---
slug: bug-n-keyword-arguments-run-in-parameter-order-not-as-written
track: N
prio: 35
type: bug
status: new
owner: ""
created: 2026-12-23
tags: [nilpy, silent]
blocked-by: []
summary: "`kw(b=f(), a=g())` runs g first: PyBindKwArgs reorders the arguments into declaration order and nothing keeps the written order. The values are right, the side effects are not. What is left of bug-n-a-container-literal-is-built-before-the-operands-to-its-left. Measured 2026-12-23."
---

# Keyword arguments run in parameter order, not as written

```python
log = []
def t(n, v):
    log.append(n)
    return v
def kw(a, b=None):
    return a, b
kw(b=t(1, 1), a=t(2, 2))
print(log)     # [2, 1]; CPython [1, 2]
```

Every argument that runs something would need a temp in written order, before
the reorder; PyOrdSpilled makes one.
