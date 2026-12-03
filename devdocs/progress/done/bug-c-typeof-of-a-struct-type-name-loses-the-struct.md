---
title: "C: typeof(struct T) is a record with no record"
status: done
owner: claude-pxx
prio: 80
area: cfront
---

A SILENT MISCOMPILE:

```c
struct ue { int next; long w; };
typeof(struct ue) v = { 3, 4 };
printf("%d %ld %d\n", v.next, v.w, (int)sizeof v);   /* gcc 3 4 16, pxx 0 0 8 */
```

The typeof(type-name) arm in ParseCDeclType took ParseCDeclType's kind but not
CTypeBaseRec, so the result was tyRecord with no record. Also
`__same_type(*p, typeof(struct ue))` answered 0, which fired i915's
container_of_user() BUILD_BUG_ON ("array dimension is negative") in
i915_gem_context.c:404 (Rainyday GPU census rerun10).

## Done 2026-12-03

The arm keeps the record (`baseRec := CTypeBaseRec`). Test
c_typeof_of_a_struct_type_name (row c_tyofsn26): struct, pointer to it, union,
typedef'd struct, typeof_member and a container_of_user-shaped static assert,
against gcc. i915_gem_context compiles.
