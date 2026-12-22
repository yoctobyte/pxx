---
track: N
prio: 25
type: bug
status: backlog
owner: ""
created: 2026-12-22
found-by: pxx nilpy session
tags: [nilpy, dict, equality]
blocked-by: []
summary: "Through a Variant, `2**70 == 2.0**70`, `3+0j == 3` and `range(3) == range(3)` answer False, so such keys are not found in a dict or set by an equal value of the other type (or, for range, by an equal range)."
---

# Three equalities PyVarEq does not know

```python
def eq(a, b):
    return a == b
print(eq(2**70, 2.0**70), eq(3+0j, 3), eq(range(3), range(3)))   # CPython: True True True
```

PyVarEq_slow has no arm for a promoted int against a float, for a complex, or
for a range. When one is added, PyVarHashKey needs the matching arm: equal keys
must hash equal. That invariant was broken for functions, bound methods and
bytes until 2026-12-22 (`d[f]` and `d[b"ab"]` were stored and never found).
