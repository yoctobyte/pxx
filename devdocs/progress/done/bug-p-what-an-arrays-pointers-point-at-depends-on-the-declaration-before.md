---
slug: bug-p-what-an-arrays-pointers-point-at-depends-on-the-declaration-before
track: P
prio: 55
type: bug
status: done
created: 2027-01-01
summary: "writeln(v[0]^) printed an enumeration value as a number, depending on an unrelated record before it"
---

# A declaration changed the output of another variable

Fixed 2027-01-01. The array type's row did not keep the name of what its pointers point at
(ArrTypePtrElemAlias), so a variable of it took the last one declared. Also:
enumerations in `pv^[0]^` and `f()[1][0]`.
Found by random nested types compared with fpc. Test: test_pointers_in_nested_arrays.
