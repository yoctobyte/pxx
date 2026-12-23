---
slug: bug-n-keyword-arguments-run-in-parameter-order-not-as-written
track: N
prio: 35
type: bug
status: done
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

## Fixed (2026-12-23, nilpy batch 13)

PyKeepKwOrder, for plain calls, methods, constructors and dataclasses: values
something can observe go into temps in written order. Left: a name collected by
`**kw` runs before the named ones (`vk(b=f(), z=g(), a=h())` runs g, f, h).

Two older bugs found on the way, both fixed here: `mk().m(q=1, p=2)` (a method
of a call result) skipped `name=` and bound by POSITION, silently; and a method
with `*rest` or `**kw` called on a fresh or untyped receiver with a keyword
naming a declared parameter crashed.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
