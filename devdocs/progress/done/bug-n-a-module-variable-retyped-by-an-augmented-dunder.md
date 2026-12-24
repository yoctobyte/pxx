---
slug: bug-n-a-module-variable-retyped-by-an-augmented-dunder
title: "p -= q at module level, where the dunder returns no instance of p's class"
track: N
type: bug
prio: 30
status: done
owner: ""
created: 2026-12-23
found-by: pxx-nilpy
tags: [nilpy, typing, dunder]
blocked-by: []
summary: "`p = P(8); p -= P(2)` with a __sub__ that returns a number raises `cannot store int into a slot that holds a class instance` at module level. In a def it works: the typing pass notes the dunder's result type. `d = d1; d -= d2` with dates is the common shape."
---

# `p -= q` at module level, where the dunder returns no instance of p's class

A module variable gets its type from its bindings (PyModuleBindingsOf), and an
augmented assignment is not one. PyAugClassDunder notes the result type for a
local (PyNoteLocalType); a global needs the same before its slot is made.

## Fixed

2026-12-24, PENDING-COMMIT. PyNoteAugmentedGlobal (compiler/pyparser.inc): the
typing pass over the module makes the variable a variant unless the operator
method is known to return the same class. Test:
test_nilpy_a_module_variable_leaves_its_class_by_augmented_assignment.

## Log
- 2026-12-24 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
