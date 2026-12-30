---
prio: 55
type: bug
status: done
---

# C: a subscript of a dereferenced array element stepped bytes

Found and fixed 2026-12-30; old, also in pin v457. Silent. Compared with gcc.

`int **f[2]; (*f[1])[1]` read one byte in, and `(*(rf + 1))[0]->b` on an array
of `struct R **` read member offset 0. IRPointerStride fell back to 1 for the
forms it does not name; it asks the C front end now.

Test: test/c_subscripts_of_dereferenced_array_elements.c
