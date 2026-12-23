---
slug: bug-n-a-container-literal-is-built-before-the-operands-to-its-left
track: N
prio: 80
type: bug
status: done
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

## Fixed (2026-12-23, nilpy batch 12): and it was wider than literals

Any operand could be overtaken. An IR value is computed where it is used; a
boxed argument, an owned temporary, a ternary and a literal are computed where
they stand. `two(f(), g())` with `a: int` and `b` untyped ran g first.

Two passes at the flush of each statement (PyFlushHoistFor): PyOrdPlace moves a
hoisted build to its use when something in front of it can be observed;
PyOrdSpill saves an earlier operand in a temp when a later one would overtake
it. Scalar trees are left alone: fib/vector probe unchanged in time, uforth's
code +0.7%.

An `elif` condition's literal was also built when an earlier arm was taken.

Left: keyword arguments,
[[bug-n-keyword-arguments-run-in-parameter-order-not-as-written]].

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
