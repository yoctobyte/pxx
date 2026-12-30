---
prio: 65
type: bug
status: done
---

# C: a later struct member took the first one's pointer level

Found and fixed 2026-12-30; old, also in pin v457. Silent. Compared with gcc.

`struct { int **a, b; }` made b a pointer (8 bytes, the members after it at
wrong offsets), and over a pointer typedef `IP *l, k;` made k an `int **`.
At file scope `IP a, *b;` made b a pointer to an unknown pointer. Later
declarators now stand on the specifiers' type plus the typedef's own levels.

Tests: test/c_later_struct_members_have_their_own_type.c, test/c_later_file_scope_pointers_over_a_pointer_typedef.c
