---
slug: bug-n-calls-with-nine-arguments-and-starred-static-calls
title: "Nine or more arguments to a closure lose its captures; starred static calls are refused"
track: N
type: bug
prio: 65
status: done
owner: "pxx nilpy"
created: 2026-12-24
found-by: seven (run 28), pxx nilpy
tags: [nilpy, closures, dispatch, silent]
blocked-by: []
summary: "`g(*xs)` with nine values into a nested def read 0 for what it captured; the same call written out shifted every value; `C.st(*xs)` against declared parameters was refused, and a subclass's static method with other parameters was called with its base's."
---

## Fixed

2026-12-24, commit PENDING-COMMIT. A nested def of over eight parameters is
bound with the layout word a collecting one has (up to sixteen); a call with a
ninth argument goes as a list. Static and class methods called with a star, or
redefined below with other parameters, are dispatched at run time
(PyStaticFamilyVaries, PyDynMethL on a class).
Tests: test_nilpy_wide_closure_calls, test_nilpy_star_into_static_methods.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
