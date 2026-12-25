---
summary: "property G: I read FG implements I"
type: feature
prio: 45
track: P
---

# A property may implement an interface

**Status: done 2026-12-25 (dupwt).** `property G: I read FG implements I1, I2;`
with a field or a method as reader, and a property of an interface or a class
type. As in fpc an object of the class converted to I is the property's value:
the object itself is not counted (a first version with forwarding methods
counted it, and a later Free of the object freed it twice).

Two getters per interface are made from tokens (DelegateInterface). The
compiler calls the function where it sees the class (DelegGetter); `as`,
Supports, GetInterface and QueryInterface find the procedure in slot 0 of the
interface's table, marked RTTI_IF_ID_DELEG.
