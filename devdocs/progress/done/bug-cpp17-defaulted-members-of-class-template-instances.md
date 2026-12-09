---
slug: bug-cpp17-defaulted-members-of-class-template-instances
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: vec() = default in a class template: 'vector has no definition to instantiate'
status: done
---

# = default members of class template instances

`CxtInstantiateFunc` treated a defaulted (or deleted) member of an instance as
a body to instantiate and failed ("vector has no definition to instantiate").
It now has nothing to do for them.

Not yet a row: a user-declared `= default` constructor of a class with a
non-trivial base is not emitted (undefined `_ZN3vecC1Ev`), for plain classes
too; that is with workstream A (emit).
