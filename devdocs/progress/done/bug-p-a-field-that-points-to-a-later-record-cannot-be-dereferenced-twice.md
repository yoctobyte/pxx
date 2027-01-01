---
slug: bug-p-a-field-that-points-to-a-later-record-cannot-be-dereferenced-twice
track: P
prio: 45
type: bug
status: done
created: 2027-01-01
summary: "r: ^TRec in a record, TRec declared below it: v.r^.p^ was refused, v.e^ printed a number"
---

# A field that points to a type declared later

Fixed 2027-01-01. `v.r^.p^` gave "dereferenced value is not a pointer" when the field was declared
`r: ^TRec` ahead of TRec; with a named `PRec = ^TRec` it was right. Such a field
now gets a hidden name for its type, which is completed with the others.
Test: test_pointers_in_nested_arrays.
