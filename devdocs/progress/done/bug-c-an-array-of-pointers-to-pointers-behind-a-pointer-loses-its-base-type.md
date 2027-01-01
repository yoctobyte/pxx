---
slug: bug-c-an-array-of-pointers-to-pointers-behind-a-pointer-loses-its-base-type
track: C
prio: 30
type: bug
status: done
created: 2026-12-30
summary: `****(r + 1)` on `short **(*r)[2]` loaded four bytes
---

# C: `****(r + 1)` on `short **(*r)[2]` loaded four bytes

Fixed 2027-01-01 with bug-c-pointer-to-array-shapes-that-are-still-lost: the
type parser keeps the base type below elements that are `T **`, and the second
declarator `(**pp)[4]` is accepted. The refused forms are in
bug-c-sizeof-and-declarators-over-pointers-to-arrays-that-are-refused.
