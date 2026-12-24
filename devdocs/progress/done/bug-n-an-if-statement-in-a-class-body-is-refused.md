---
slug: bug-n-an-if-statement-in-a-class-body-is-refused
title: "an if statement in a class body is refused"
track: N
type: bug
prio: 35
status: done
owner: ""
created: 2026-12-24
found-by: pxx nilpy
tags: [nilpy, parser, class-body]
blocked-by: []
summary: "`class C:` followed by `if sys.platform == 'linux': x = 1` or a conditional `def` is a compile error: expected 'def' before 'if'. CPython runs a class body like any other suite."
---

# Repro

```python
class C:
    if True:
        x = 1
print(C.x)
```

    error: expected 'def' before 'if'

## Fixed

PENDING-COMMIT: every executable statement was refused, not only `if`
(loops, `a, b = 1, 2`, `x += 1`, a call, `try`, `with`, `del`, `import`).
`PySubClassStmts` (pysub.inc) folds an `if` whose condition is known
(`TYPE_CHECKING`, `sys.version_info >= (..)`, a constant) to its arm, so its
defs stay methods; other statements run just before the class on hidden
variables and the class binds each name to its variable. A def chosen at run
time gets a method that hands the call on. Refused with a message: a statement
that uses a decorated def or a nested class of the same body, and `locals()`.
Tests: `test_nilpy_class_body_statements`, `_more`.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
