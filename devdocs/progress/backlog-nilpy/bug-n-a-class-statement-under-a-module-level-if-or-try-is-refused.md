---
track: N
prio: 45
type: bug
status: backlog
owner: ""
created: 2026-12-22
found-by: pxx nilpy session
tags: [nilpy, classes, parse]
blocked-by: []
summary: "`if cond: class X: ...` at module level is `error: expected expression` on the class keyword. The try/except ImportError fallback class is the common real use. Loud."
---

# A class statement under a module-level if or try is refused

```python
if True:
    class X:
        v = 1
    print(X.v)     # CPython: 1    pxx: error: expected expression
```

PyNestedClassHoist (pylexer.inc) is the place: a class defined ONCE under the
suite can move in front of the statement. Two definitions in two arms need a
hidden name each and `X = <hidden>` left in place, as PyCondDefRebind does for
defs; X is then a class value, with that path's limits.
