---
prio: 65
type: bug
status: done
---

# C: a pointer declared after a pointer to an array took its row

Found and fixed 2026-12-30; old, also in pin v457. Silent. Compared with gcc.

`int (*p)[5] = &a, *q = a;`: `*q` was an address and `q + 1` stepped 20 bytes.
With `typedef int (*rowp)[5];`, b in `rowp a, b;` was an int.
`int (**c)[5]` as a member no longer reads as a pointer to an array.

Tests: test/c_pointers_declared_after_a_pointer_to_array.c, test/c_pointer_to_array_typedefs_in_every_scope.c
