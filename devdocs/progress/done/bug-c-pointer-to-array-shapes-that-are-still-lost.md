---
slug: bug-c-pointer-to-array-shapes-that-are-still-lost
track: C
prio: 45
type: bug
status: done
created: 2026-12-30
summary: pointer-to-array shapes lost through typeof, members, results and arrays
---

# C: pointer-to-array shapes lost through typeof, members, results and arrays

Fixed 2027-01-01. All were silent: a wrong element, a wrong `sizeof`, or a crash;
all also in v458.

- `typeof(&a)`, `typeof(&p)`, `typeof(*p)` and `typeof` of a member lost the row.
- `int (**c)[5]`, `rowp *c`, `T **c` as a member, a result, a typedef, a result
  through a function pointer, and arrays of any of these.
- `char *(*)[2]` and `typedef char *NA[2]; NA *`, `NA **`: what the elements
  point at, in the same places.
- a later declarator of a list, `rowp a, *b;`, `(*a)[n] = x, (*b)[n] = a`.
- `_Generic` could not tell `int (*)[4]` from `int *`.

A field, a result, a signature and a typedef now carry what a variable carries
(the row at one or two levels, and the elements' pointee); lists over such a
typedef are split into single declarations. Three levels above an array are an
error. Tests: the c_pointer_to_array_ files, compared with gcc.
