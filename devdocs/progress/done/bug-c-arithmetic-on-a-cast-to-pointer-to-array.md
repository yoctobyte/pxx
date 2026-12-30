---
prio: 60
type: bug
status: done
---
# C: `*((int (*)[4])v + 1)` and other pointers to rows loaded or stepped by the element

Reported by pxx (2026-12-30); an old fault, in v457 too. No diagnostic.

- `*((int (*)[4])v + 2)`, `2 + p` and `(c ? p : q)[i][j]`: the readers of a
  pointer-to-array shape stopped at the comma a cast is built as, at the
  integer of `2 + p`, and at a conditional.
- `**(p + 1)` on `int (*p)[3][4]`, `(p + 1)[i][j][k]`: a second step through the
  pointee, and an index of a sum, used the wrong stride.
- `(*(p + 1))[1].f`, `p[1]->f`, `(p[1] + 2)->f` on rows of structs: the row did
  not carry the element record and the field was read at offset 0.
- `***(names + 1)`, `*p[1] + 1`, `(**(p + 1))->f` on rows of pointers: what the
  elements point at was lost.
- `sizeof` and pointer differences of all of these.

One reader (`CPtrToArrShape`, with `CArithPtrSide`, `CArrayRowShape` and
`CRowPtrElem`) now answers for every spelling. Tests: the matrices
c_pointers_to_rows_in_every_spelling, ..._of_every_element_type and
..._of_pointers (about 1,950 cases, compared with gcc).
