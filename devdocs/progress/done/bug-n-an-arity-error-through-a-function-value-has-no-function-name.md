---
slug: bug-n-an-arity-error-through-a-function-value-has-no-function-name
title: "an arity error through a function value has no function name"
track: N
type: bug
prio: 10
status: done
owner: ""
created: 2026-12-24
found-by: pxx nilpy
tags: [nilpy, message]
blocked-by: []
summary: "`f5(*[1, 2, 3, 4, 5, 6])` through a value says `takes 5 positional arguments but 6 were given`; CPython puts `f5() ` in front. The name is in the signature record only when the program reads some `__name__` (PyProgramReadsFuncName). Emitting it always costs data for every def."
---

## Fixed

2026-12-25, commit PENDING-COMMIT. x86-64 and aarch64 always emit the name (a
2.4 MB program stays the same size to the page); the small targets still only
when something reads it. `<function f at ..>` and `<bound method K.m of ..>`
have it too.

## Log
- 2026-12-25 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
