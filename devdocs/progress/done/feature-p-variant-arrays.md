---
summary: "VarArrayCreate, VarArrayOf, v[i] on a Variant"
type: feature
prio: 30
track: P
---

# Variant arrays

`VarArrayCreate`, `VarArrayOf`, `VarArrayHighBound` and `v[i]` do not exist.
Their main users are database code (`Locate('a;b', VarArrayOf([1, 'x']), [])`)
and OLE.

Needs a variant tag that owns a counted block (element type, bounds,
elements), its copy (fpc copies the array on assignment) and release in the
variant runtime, and an AN_INDEX arm for a Variant base.

Done 2026-12-26: an object behind the interface tag, copied at the first store when shared; v[i, j] is __VarArrayElem(v, 2, i, j, 0, 0)^. At most four indexes; no VarArrayLock (the elements are Variants), no conversion from and to dynamic arrays. test_variant_arrays.
