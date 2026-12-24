---
slug: bug-n-a-generator-cannot-be-sent-to
title: "`x = yield v`, send() and a generator's return value are refused"
track: N
type: bug
prio: 55
status: done
owner: "pxx nilpy"
created: 2026-12-24
found-by: pxx nilpy
tags: [nilpy, generators]
blocked-by: []
summary: "`x = yield v` stopped with 'undefined variable (yield)', a generator had no send(), StopIteration.value did not exist and `r = yield from g()` was refused."
---

## Fixed

2026-12-24, commit PENDING-COMMIT. PySubYieldValues (compiler/pysub.inc) puts
the yield ahead of its statement and reads what was sent with pygen_sent();
`x = yield from e` is a loop over pygen_from/pygen_more/pygen_result.
Test: test_nilpy_generator_send.

Left: two yields in one statement is an error that says so.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
