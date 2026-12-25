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
