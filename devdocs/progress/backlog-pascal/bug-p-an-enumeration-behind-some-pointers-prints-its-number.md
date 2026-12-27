---
summary: "WriteLn(r.p^) with p: ^TE without a name of its own, a[0]^ with an array of PTE and pa^[0] with a pointer to an array of TE print the number"
type: bug
prio: 25
track: P
---

Left over from bug-p-a-dereferenced-pointer-to-an-enumeration-prints-its-number.
A field without a named pointer type, an element of an array of pointers and a
pointer to an array have no place that says which enumeration it is.
