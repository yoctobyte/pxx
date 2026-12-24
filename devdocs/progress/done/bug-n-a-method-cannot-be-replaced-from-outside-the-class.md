---
slug: bug-n-a-method-cannot-be-replaced-from-outside-the-class
title: "A method replaced on an instance or in the constructor kept answering the class's own"
track: N
type: bug
prio: 70
status: done
owner: "pxx nilpy"
created: 2026-12-24
found-by: pxx nilpy
tags: [nilpy, classes, silent]
blocked-by: []
summary: "`c.m = f` and `if cb: self.on = cb` for a method m/on of the class were ignored by every call, silently; `C.m = f` was refused. A plain function in a class body (`on = go`) got its first argument as self."
---

## Fixed

2026-12-24, commit PENDING-COMMIT. PySubReassigned (compiler/pysub.inc) turns
such a method into a function in a class attribute; PyBindSlotFn (pylib) binds
what is read through an instance; PyAttrHoldsFn picks the shared slot for an
attribute that holds a function.
Tests: test_nilpy_method_replaced_from_outside, test_nilpy_function_stored_on_a_class.

Left: a class with a base from another module keeps the old behaviour, as does
a store through a computed name (`setattr(o, name, f)`) or an attribute name
some other class uses for plain data.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
