---
slug: bug-n-an-arity-error-through-a-function-value-has-no-function-name
title: "an arity error through a function value has no function name"
track: N
type: bug
prio: 10
status: backlog
owner: ""
created: 2026-12-24
found-by: pxx nilpy
tags: [nilpy, message]
blocked-by: []
summary: "`f5(*[1, 2, 3, 4, 5, 6])` through a value says `takes 5 positional arguments but 6 were given`; CPython puts `f5() ` in front. The name is in the signature record only when the program reads some `__name__` (PyProgramReadsFuncName). Emitting it always costs data for every def."
---
