---
summary: "Inside a method a global variable hid the class's property, method or class var of the same name"
type: bug
prio: 80
track: P
---

# A global hid a property, method or class var of the same name

**Status: fixed 2026-12-25 (dupwt).** Silent wrong values: in a method, a bare
`Count` read the program's global `Count` when the class had a property, a
method or a class var of that name. Only fields won. OwnFieldBeatsSym asks about
every member now, NamedSym is the lookup for a name the program wrote, and a
member that is private in another unit does not hide anything (it did, for
fields). A routine's own typed constant wins over the member.
