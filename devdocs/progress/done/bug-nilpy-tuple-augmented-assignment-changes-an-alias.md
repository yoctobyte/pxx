---
track: N
prio: 50
type: bug
blocked-by: []
summary: "`t += (3,)` on a tuple and `f |= {2}` on a frozenset extended the shared object, so every other name for it changed too."
status: done
---

# Augmented assignment on a tuple

## Fixed

`PyAugListNode`: the target gets a copy first when the object is a tuple or
frozenset at run time. Bare names, attributes and variant fields.

Test: test_nilpy_tuple_augmented_assignment_binds_a_new_one.

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
