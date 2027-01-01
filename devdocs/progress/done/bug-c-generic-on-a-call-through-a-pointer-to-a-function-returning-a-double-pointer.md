---
slug: bug-c-generic-on-a-call-through-a-pointer-to-a-function-returning-a-double-pointer
track: C
prio: 15
type: bug
status: done
created: 2026-12-30
summary: `_Generic` on a call through a function pointer that returns `T **` found no association
---

# C: `_Generic` on a call through a function pointer that returns `T **` found no association

Fixed 2027-01-01: the signature of a function pointer records the levels and the
base of its result, in its key too. Test: c_pointer_to_array_reached_through.c.
