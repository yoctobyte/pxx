---
title: "C: `typedef T name[]` declares one T, not an array sized by its initialiser"
status: done
owner: claude-pxx
prio: 80
area: cfront
---

A SILENT MISCOMPILE:

```c
typedef int ia[];
static const ia x = { 1, 2, 3 };
int main(void) { printf("%d %d\n", (int)sizeof(x), x[2]); }   /* gcc: 12 3 */
```

CTypedefReadDims skipped an empty `[]`, so the typedef recorded the element
type alone: x was one int, sizeof 4, and x[2] read past it. With a struct
element (`typedef struct qp_entry qp_table[]`, AMD's rc_calc_fpu.c) the
assignment `table = qp_table_444_8bpc_max` was refused as "an assignment
between a struct and a scalar", and some local shapes crashed.

## Done 2026-12-03

The typedef remembers that it is unsized (CTypedefUnsized, surfaced as
CTypeTypedefUnsized). An object declared with it, global or local, scalar or
struct element, becomes an array whose length its initialiser decides, exactly
as `T x[] = {...}`. Test c_unsized_array_typedef (rows c_tdunsz26,
c_tdunsz26_i386) against gcc; the census row rc_calc_fpu compiles.
