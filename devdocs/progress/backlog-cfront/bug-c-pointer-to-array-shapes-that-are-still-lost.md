---
prio: 45
type: bug
status: backlog
---

# C: pointer-to-array shapes that are still lost

Found 2026-12-30, all silent, all old (also in v457):

- `int a[5]; typeof(&a) p = &a;`: `sizeof *p` is 8 and `(*p)[1]` is wrong.
  `typeof(&pa)` of an `int (*pa)[5]` loses the row too.
- a member `int (**c)[5];` or `rowp *c;`: `sizeof **c` is 4, gcc 20 (the
  element read `(**c)[2]` is right). A member has no place for the row.
- `int n = 5, (*a)[n] = x, (*b)[n] = a;`: `sizeof *b` is 4, gcc 20.
- `short **sf[2][2]; ****sf` reads 4 bytes, not 2.
