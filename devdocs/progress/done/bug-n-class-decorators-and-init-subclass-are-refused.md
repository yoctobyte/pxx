---
slug: bug-n-class-decorators-and-init-subclass-are-refused
title: "class decorators, __init_subclass__ and class attributes made from outside are refused"
track: N
type: bug
prio: 50
status: done
owner: ""
created: 2026-12-24
found-by: pxx nilpy
tags: [nilpy, classes]
blocked-by: []
summary: "`@register class C`, `class D(B, tag=1)` with an `__init_subclass__`, and `C.new = 1` where no class body has `new` were compile errors."
---

## Fixed

PENDING-COMMIT: PySubClassDecos calls the decorator behind the class (one that
answers another object raises TypeError when it runs), PySubInitSub calls
`__init_subclass__` behind every subclass, and PyClsAttrRefSet makes a slot for
an attribute no class body has. Tests: `test_nilpy_class_decorators`,
`test_nilpy_init_subclass`, `test_nilpy_class_attribute_made_from_outside`.
Not done: a class and its base that both have an `__init_subclass__` (refused).

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
