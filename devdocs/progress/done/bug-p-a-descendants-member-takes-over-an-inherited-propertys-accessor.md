---
summary: "class with its own private FName: the inherited property Name (read FName, in another unit) used the new field"
type: bug
prio: 80
track: P
---

# A descendant's member took over an inherited property's accessor

**Status: fixed 2026-12-25 (dupwt).** `property Name: string read FName write
FName` in a unit's class, with FName private, and a program's descendant with a
private FName of its own: the property read and wrote the descendant's field.
With two fields of one type nothing was reported. A non-virtual GetX in the
descendant took over `read GetX` the same way.

Accessors are names, looked up at each use in the receiver's class. They are
looked up in the class that declares the property now (PropAccessorClass), and
the receiver is seen as that class (ToPropOwner). RTTI does the same, and calls
the override of a virtual accessor.
