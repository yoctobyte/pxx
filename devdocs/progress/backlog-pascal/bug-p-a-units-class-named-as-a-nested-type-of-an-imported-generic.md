---
summary: "unit with its own class TC that specializes an imported generic whose class nests a TC: unresolved forward TC.Push"
type: bug
prio: 30
track: P
---

The class row of the nested type takes its qualified name (AddClassLikeType), its
method procs keep the bare one, and the bodies of the unit's own TC bind to them.
In one file it works; the case needs the generic in another unit.
