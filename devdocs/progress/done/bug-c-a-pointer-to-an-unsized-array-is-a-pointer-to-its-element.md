---
slug: bug-c-a-pointer-to-an-unsized-array-is-a-pointer-to-its-element
track: C
prio: 60
type: bug
status: done
owner: claude-dupwt
created: 2026-12-04
closed: 2026-12-04
found-by: claude-dupwt, systemd 259 census tail (basic/tmpfile-util.c unlink_tempfilep)
tags: [cfront, declarator, wrong-code, generic]
summary: "`T (*p)[]` was recorded as a plain `T *`: the `[]` dimension evaluated to 0, which means 'not an array'. So `*p` was one T. A `char (*p)[]` parameter crashed in printf(\"%s\", *p), `int (*gp)[] = &tbl; (*gp)[2]` returned an address, and _Generic on `*p` matched nothing (systemd's const_generic endswith)."
---

# A pointer to an unsized array is a pointer to its element

Silent wrong code, not only a refused _Generic. The pointer-to-array
declarator in ParseCDeclType now gives an empty first `[]` a row length of
1. `*p` is then the array: it decays to a T* at the same address, and
`(*p)[i]` flattens to element i. Only `p + 1` and `sizeof *p` see the 1,
and C rejects both on an incomplete type.

Row c_ptrunsz26 (gcc-identical) covers a parameter, a global, a local, a
struct field, and _Generic / const_generic on `*p`. The six existing
pointer-to-array rows are unchanged.
