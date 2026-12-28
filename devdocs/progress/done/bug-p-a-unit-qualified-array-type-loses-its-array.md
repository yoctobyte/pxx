---
summary: "x: someunit.TArr was a scalar"
type: bug
prio: 60
track: P
---

# x: someunit.TArr was a scalar

**Status: fixed 2026-12-28 (dupwt).** type A = someunit.TArr, variables, fields, parameters and results: indexing refused, SizeOf wrong. After a uses clause the three tokens become one name with a row that points at the array type of the unit (MergeQualifiedArrayTypes).
