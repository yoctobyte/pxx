---
slug: bug-n-a-def-whose-name-is-rebound-later-is-none-before-that
track: N
prio: 45
type: bug
status: new
owner: ""
created: 2026-12-23
tags: [nilpy]
blocked-by: []
summary: "`def ap(x): ..`, a call, then `ap = 5` at module level: the call raises TypeError 'object is not callable -- the name is None'. The name is a variable from the start and the def never stores itself in it. Measured 2026-12-23, old."
---

# A def whose name is rebound later is None before that

```python
def ap(x):
    return x + 1
def go():
    return ap(1)
print(go())     # TypeError; CPython 2
ap = 5
print(ap)
```

The `def` statement has to assign the function value to the variable when the
module also binds the name another way.
