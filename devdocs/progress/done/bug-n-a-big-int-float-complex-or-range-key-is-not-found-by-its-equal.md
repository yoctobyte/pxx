---
track: N
prio: 25
type: bug
status: done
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

## Fixed

PyVarEq compares a big int with a float exactly and ranges by content, and
PyVarHashKey hashes them alike. Found along the way and fixed with it: int(),
round(), math.floor/ceil/trunc of a float beyond 2^63 saturated and of a NaN
gave 0. A float held in a variant now gives the exact int; a statically typed
one, whose result is typed Int64, raises OverflowError; inf and NaN raise as in
CPython. `{2**3, 1}` is a set. Test:
test_nilpy_int_of_a_large_float_and_number_keys.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
