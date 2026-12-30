---
prio: 55
type: bug
status: done
---

# C: typeof(&p) of a pointer p was a pointer to an unknown pointer

Found and fixed 2026-12-30; old, also in pin v457. Silent. Compared with gcc.

`typeof(&p) e = &p; (*e)[1]` read one byte in, not one element: a SWAP macro
over pointers was right only by luck.

Test: test/c_typeof_the_address_of_a_pointer.c
