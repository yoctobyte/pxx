---
track: N
prio: 45
type: bug
status: done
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

## Fixed 2026-12-22

The class moves in front of the statement (PyClassRebind); several arms get a
name each and bind it in the arm. Refused as before when the class statement
evaluates a name bound earlier in the same suite, or when something other than
a class statement also binds the name (`try: from m import X` /
`except ImportError: class X`): split off as
bug-n-a-fallback-class-in-an-except-importerror-arm-is-refused.
Test: test_nilpy_a_class_under_a_module_level_if_or_try.

## Log
- 2026-12-22 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
