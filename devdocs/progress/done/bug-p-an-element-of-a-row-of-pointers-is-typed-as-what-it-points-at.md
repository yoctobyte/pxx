---
slug: bug-p-an-element-of-a-row-of-pointers-is-typed-as-what-it-points-at
track: P
prio: 70
type: bug
status: done
created: 2027-01-01
summary: "v: array of array[0..1] of PInteger; v[1][0] := @z stored through the wrong type (v458 too)"
---

# Rows of pointers in a dynamic array

Fixed 2027-01-01. `v[1][0]` was taken for a subscript of the pointer `v[1]`, so storing into it
crashed and reading it gave part of a value; `v[1, 0]` was right. Silent in v458.
Found by random nested types compared with fpc. Test: test_pointers_in_nested_arrays.
