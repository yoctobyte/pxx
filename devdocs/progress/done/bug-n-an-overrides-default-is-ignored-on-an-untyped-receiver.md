---
slug: bug-n-an-overrides-default-is-ignored-on-an-untyped-receiver
title: "`for o in [C(), D()]: o.go()` uses C's default for D.go"
track: N
type: bug
prio: 60
status: done
owner: "pxx nilpy"
created: 2026-12-24
found-by: pxx nilpy
tags: [nilpy, dispatch, silent]
blocked-by: []
summary: "With `def go(self, k=1)` overridden by `def go(self, k=2)`, a call on a receiver of unknown type passed 1 to the override, and so did a typed one that passes another argument by keyword. Silent."
---

## Fixed

2026-12-24, commit PENDING-COMMIT. Such a family is dispatched at run time,
which reads the defaults of the function it found (PyFamilyDefaultsDiffer,
PyOverridesVary). Test: test_nilpy_override_default_any_receiver.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
