---
slug: bug-c-typeof-of-an-array-object-is-its-element-type
track: C
prio: 60
type: bug
status: done
owner: claude-dupwt
created: 2026-12-04
closed: 2026-12-04
found-by: claude-dupwt, systemd 259 census tail (src/shared/exec-util.c)
tags: [cfront, typeof, builtin]
summary: "typeof(arr) of an array object gave the element type: a declaration through it was a scalar (the initializer wrote past it, SIGSEGV), and __builtin_types_compatible_p called an array of pointers compatible with a pointer, so systemd's ELEMENTSOF took its void arm and a _Static_assert failed."
---

# typeof of an array object is its element type

    static const char *const strs[] = {"a", "b", "c"};
    _Static_assert((1 << ELEMENTSOF(strs)) - 1 == 7, "");   /* failed */
    typeof(ia) x = {5, 6, 7, 8};                           /* SIGSEGV */

ELEMENTSOF is `choose_expr(!types_compatible_p(typeof(x), typeof(&*(x))),
sizeof(x)/sizeof((x)[0]), (void)0)`.

## Fix (cparser.inc)

- ParseCDeclType's typeof(expr) arm: an IDENT or FIELD that NodeArrShape
  calls an array puts its dims where an array typedef's go
  (CTypeTypedefNDims/Dims/ArrLen), so declarations through it are arrays.
  `typeof(&arr)` records them too, marked as behind one pointer
  (CTypeTdDimsOuter = 1) for the type key only.
- CParseOneTypeKey (types_compatible_p) appends those dims: `[4]` for the
  array type itself, `P[4]` for a pointer to it. Pointer levels outside
  the array come from CTypeTdDimsOuter, or for a typedef from
  CTypePtrDepth - CTypeTdLvl plus written stars. So `typeof(ia)` matches
  `int[4]` and `A4` and not `int *`; `typeof(&ia)` matches `A4 *`.

Row c_tyarr26 (gcc-identical): sizes of typeof-declared 1-D, 2-D, member,
struct and pointer arrays, the compatibility matrix, ELEMENTSOF in a
_Static_assert.
