---
slug: bug-p-pointers-to-arrays-in-nested-dynamic-arrays-read-the-wrong-memory
track: P
prio: 70
type: bug
status: done
created: 2027-01-01
summary: "v: array of array of ^TArr; v[1][0]^[2] read other memory (v458 too)"
---

# Pointers to arrays, two array levels deep

Fixed 2027-01-01. `v[1][0]^[2]` with `v: array of array of ^TArr` (or a fixed array of such
arrays, or a field, or behind a pointer) printed garbage or crashed: what an
element points at was only looked up for `v[0]`. ArrayBaseOfElem now walks past
the levels that are arrays themselves. Silent in v458.
Found by random nested types compared with fpc. Test: test_pointers_in_nested_arrays.
