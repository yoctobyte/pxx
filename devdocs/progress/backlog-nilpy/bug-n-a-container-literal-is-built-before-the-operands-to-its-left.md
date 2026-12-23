---
slug: bug-n-a-container-literal-is-built-before-the-operands-to-its-left
track: N
prio: 80
type: bug
status: new
owner: ""
created: 2026-12-23
tags: [nilpy, evaluation-order, silent]
blocked-by: []
summary: "A list/dict/set/tuple literal, a comprehension or a star argument is hoisted in front of its whole statement, so an operand or argument to its LEFT with a side effect runs after it: `bump(o) + [o.v]` and `two(bump(o), [o.v])` read o.v before bump. Silent wrong values; 15 of 19 probe rows differ from CPython (2026-12-23)."
---

# A container literal is built before the operands to its left

```python
class B:
    def __init__(self):
        self.v = 0
def bump(o):
    o.v += 1
    return [o.v]
def two(a, b):
    return (a, b)
print(bump(B()) + [1])        # fine
b = B(); print(bump(b) + [b.v])       # [1, 0]     CPython [1, 1]
b = B(); print(two(bump(b), [b.v]))   # ([1], [0]) CPython ([1], [1])
b = B(); print(bump(b) == [b.v])      # False      CPython True
b = B(); print({b.v: 1, len(bump(b)): [b.v]})
```

Also wrong: method, keyword and star arguments, `in`, `*`, f-strings, a
comprehension on the right. Right: `and`/`or`/ternary, which fold each
operand's setup into that operand (PyFoldHoistSince), and elements of one
literal.

PyHoistStmt queues the build for the enclosing statement. Either spill the
operands to the left into temporaries when a later operand hoists, or fold the
build into its own place.
