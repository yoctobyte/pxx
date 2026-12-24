---
slug: bug-n-a-function-stored-on-a-class-from-outside-does-not-bind
title: "a function stored on a class from outside does not bind as a method"
track: N
type: bug
prio: 35
status: done
owner: ""
created: 2026-12-24
found-by: pxx nilpy
tags: [nilpy, classes]
blocked-by: []
summary: "`cls.describe = lambda self: ..` in a class decorator, or `C.go = go`: `C().describe()` is refused at compile time, `objs[0].describe()` raises TypeError (no self passed)."
---

Both are loud. The class slot holds a function value; reading it through an
instance has to answer a bound pair (pybound_new_sig). Two things are in the
way: the function's signature record counts self as a parameter, a method's
does not, so the pair needs a derived record (one less in ReqN, TotN and Star,
Dflts and Names one on); and a def's first parameter is a Variant where a
method's Self is a pointer. The static route is the "has no method" error of
PyParseClassMethodCall, which can ask PyDynAttrEverAssigned.

## Fixed

2026-12-24, commit PENDING-COMMIT. A function a class attribute holds is bound
when it is read through an instance (PyBindSlotFn, pylib): a def through a block
that holds self as a Variant and a derived signature record, a closure through
PySlotFnCall. The static call asks PyDynAttrEverAssigned.
Test: test_nilpy_function_stored_on_a_class.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
