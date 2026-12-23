---
slug: bug-n-a-lambda-or-def-reading-a-nonlocal-name-sees-an-old-value
track: N
prio: 60
type: bug
status: done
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

## Fixed

Not only nonlocal: `g = lambda: k; k = 7; g()` was 1, and a lambda or def made
in a loop kept its own turn's value. `PyNameNeedsCell` finds the names a
function value must see change: captured, and bound again after it, in a loop
around it, or by a nonlocal. Those become frame cells (a class, str or big int
one is laid out as a variant), and a lambda binds the cell as a nested def does.
Any other capture stays by value and costs nothing; so does the `key=` lambda of
sorted/min/max/sort. A def nested deeper passes the cell on.

Lambdas of four to eight parameters are compiled now, not interpreted.

Left: a comprehension's own variable
(bug-n-a-lambda-in-a-comprehension-keeps-each-turns-value).

Tests: test_nilpy_a_function_value_sees_the_variable_change,
test_nilpy_a_captured_variable_cell_is_released,
test_nilpy_a_lambda_of_up_to_eight_parameters.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
