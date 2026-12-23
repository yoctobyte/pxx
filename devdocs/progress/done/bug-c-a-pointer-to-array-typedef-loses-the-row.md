---
slug: bug-c-a-pointer-to-array-typedef-loses-the-row
title: "C: a pointer-to-array typedef was unregistered or a pointer to the element"
track: c
prio: 50
type: bug
status: done
created: 2026-12-23
found-by: pxx2 (bug-c-a-function-pointer-returning-a-pointer-to-an-array-is-not-parsed)
owner: pxx2
blocked-by: []
summary: "`typedef int (*rowp)[4];` registered nothing (`rowp q` = undeclared identifier); `typedef row4 *rowp;` registered a pointer to the ELEMENT (q++ stepped 4, sizeof *q = 4, r[2][0] read element 2). And `T *p = &g4[1]` at file scope counted elements, not rows (pinned too)."
---

Silent in the second spelling: `rowp q = g4; q++; (*q)[1]` gave 3 (gcc 6).

Fix (cparser.inc, defs.inc):
- CTypedefPtrArrNDims/Dims: a pointer typedef's pointee row, recorded for
  `typedef row4 *rowp` and for the `(*rowp)[N]` declarator (now registered).
- ParseCDeclType: a bare use is `int (*q)[4]`'s state; with a star,
  `int (**pp)[4]`'s.
- Locals, globals and struct members stamp it (they stamped only array
  typedefs and the inline declarator).
- File-scope `&a[i]` with fewer subscripts than dims multiplies by the
  spans not written.

Rows: c_pointer_to_array_typedef (locals, globals, `rowp *`, params,
return, member, cast, sizeof, 2-D pointee, `rowp (*rf)(int)`; gcc's
output), c_asm_prefetch_hints (found on the way by gcc 14: pxx's
assembler had no prefetch*).
