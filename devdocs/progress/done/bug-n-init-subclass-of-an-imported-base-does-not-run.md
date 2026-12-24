---
slug: bug-n-init-subclass-of-an-imported-base-does-not-run
title: "`__init_subclass__` of a base from another module does not run"
track: N
type: bug
prio: 45
status: done
owner: "pxx nilpy"
created: 2026-12-24
found-by: pxx-nilpy
tags: [nilpy, classes, silent]
blocked-by: []
summary: "`import m` and `class Q(m.P): pass` did not run P's __init_subclass__: the token pass sees the main file before the imported one."
---

## Fixed

2026-12-24, commit PENDING-COMMIT. The call is written behind every class with a
base from another module; the parser drops it when no class above has the
method. Test: test_nilpy_init_subclass_imported.

Left: a class that has an `__init_subclass__` of its own besides an imported
base's does not run the base's.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
