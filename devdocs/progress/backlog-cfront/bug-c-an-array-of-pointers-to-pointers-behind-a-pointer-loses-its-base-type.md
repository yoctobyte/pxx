---
prio: 30
type: bug
status: open
---
# C: `****(r + 1)` on `short **(*r)[2]` loads four bytes

The type parser records the elements' pointee (`CTypePtrArrElemPteTk`) only at
one star, so for a pointer to an array of `T **` the base type is lost and the
last load is an int. `short **a[2][2]` itself was not checked.

Also refused, with an error: `int (*q)[4] = a, (**pp)[4] = &p;` (the second
declarator), `sizeof (*fp)()[1]`, and `sizeof (((int (*)[4])v))[1]`.
