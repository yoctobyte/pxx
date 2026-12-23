---
track: N
prio: 50
type: bug
blocked-by: []
summary: "`A()` or `A(1)` on an __init__ needing more arguments compiled and ran it on whatever the registers held, a segfault as a rule. CPython raises TypeError."
status: done
---

# Too few constructor arguments

## Fixed

`PyClassCreate` counts what is left without a value or a default and raises
CPython's TypeError before the construction. A `str` parameter no longer takes
'' silently for the program's own `__init__`.

Test: test_nilpy_too_few_constructor_arguments_raise. Not covered: `raise D`
with the bare class, which still builds D without its argument.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
