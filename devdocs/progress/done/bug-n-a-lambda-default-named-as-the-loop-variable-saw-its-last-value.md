---
slug: bug-n-a-lambda-default-named-as-the-loop-variable-saw-its-last-value
title: "`[lambda x, i=i: x + i for i in range(3)]` at module level gave three times the last i"
track: N
type: bug
prio: 65
status: done
owner: "pxx nilpy"
created: 2026-12-24
found-by: pxx nilpy
tags: [nilpy, lambda, comprehension, silent]
blocked-by: []
summary: "The loop variable's hidden name replaced the parameter's in the lambda body, silently."
---

## Fixed

2026-12-24, commit PENDING-COMMIT. PyRenameIdentRange leaves the body of a
lambda that takes the name alone.
Test: test_nilpy_lambda_default_named_as_the_loop.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
