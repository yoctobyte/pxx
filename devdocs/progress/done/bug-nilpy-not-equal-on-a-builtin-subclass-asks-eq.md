---
track: N
prio: 12
type: bug
blocked-by: []
summary: "A class over tuple with only `__eq__`: `!=` in CPython is tuple's own `__ne__`; here it is the opposite of `__eq__`."
status: done
---

# `!=` on a class over a builtin

    class V(tuple):
        def __eq__(self, o): return self[0] == o[0]
    [V((1, 2))][0] != V((1, 9))     # True in CPython, False here

## Fixed

Such a class gets a `__ne__` that compares the contents (PySubBuiltinNe). With it: a `__ne__` a class writes itself is asked behind an untyped receiver too; `!=` negated `__eq__` there.
Commit PENDING-COMMIT. Test: test_nilpy_not_equal_dunder.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
