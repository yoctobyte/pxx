---
slug: bug-n-a-lambda-in-a-comprehension-keeps-each-turns-value
track: N
prio: 35
type: bug
status: done
owner: ""
created: 2026-12-23
tags: [nilpy, silent]
blocked-by: []
summary: "`[f() for f in [lambda: j for j in range(3)]]` in a def answers [0, 1, 2]; CPython [2, 2, 2]. The comprehension variable is not a local of the frame, so PyNameNeedsCell never makes it a cell."
---

# A lambda in a comprehension keeps each turn's value

A `for` statement does it right since PyNameNeedsCell. The comprehension's own
variable is allocated while the comprehension is parsed, after the cells.

## Fixed

In a def, a comprehension variable that a lambda in it reads is a frame cell
(`PyCompNameInLambda`), made once per evaluation of the comprehension. Test:
`test_nilpy_lambda_in_a_comprehension_shares_the_variable`.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
