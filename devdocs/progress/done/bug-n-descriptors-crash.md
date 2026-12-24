---
slug: bug-n-descriptors-crash
title: "A descriptor in a class body crashes"
track: N
type: bug
prio: 50
status: done
owner: ""
created: 2026-12-24
found-by: pxx nilpy
tags: [nilpy, classes]
blocked-by: []
summary: "`x = Typed()` with a class that has `__get__`/`__set__`/`__set_name__` compiled and then died with a segmentation fault."
---

## Fixed

PENDING-COMMIT: PySubDescriptors makes it a hidden class attribute and a property that calls the methods; `__set_name__` runs behind the class. Test: `test_nilpy_descriptors`. Not done: reading the descriptor through the class (`A.x`), `__delete__`.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
