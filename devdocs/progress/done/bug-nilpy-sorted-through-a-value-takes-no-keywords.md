---
track: N
prio: 20
type: bug
blocked-by: []
summary: "`s = sorted; s(x, reverse=True)` raises TypeError 'this callable value carries no parameter names'. A direct call takes key= and reverse=."
status: done
---

# sorted through a value takes no keywords

```python
s = sorted
print(s([3, 1, 2], reverse=True))
```

CPython prints `[3, 2, 1]`. Here it is a TypeError at run time, and so is
`f(*a, **{"reverse": True})` with `sorted` passed as `f`. `max` and `min` with
`key=` through a value are the same case.

`print` through a value takes its keywords since batch 39: the helper has the
shape `(args: TPyList; kw: TPyDict)` and `PyBuiltinValueNameAhead` marks its two
slots. `sorted`, `max` and `min` can go the same way.

## Fixed

2026-12-24, commit PENDING-COMMIT. PySubBuiltinValues (compiler/pysub.inc) writes
`sorted`, `max` and `min` as values as lambdas that take their keywords, and does
the same for isinstance, issubclass, getattr, hasattr, setattr, round, format,
next, range and type, which could not be values or answered wrongly.
Test: test_nilpy_builtins_as_values.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
