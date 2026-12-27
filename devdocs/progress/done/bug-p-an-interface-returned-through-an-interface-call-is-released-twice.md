---
summary: "a := i.Get, i an interface, a routine or method value or a metaclass: the object was released twice, a crash"
type: bug
prio: 95
track: P
---

# a := i.Get, i an interface, a routine or method value or a metaclass: the object was released twice, a crash

**Status: fixed 2026-12-27 (dupwt).** Only direct and virtual calls handed the reference over, and cleared the
temporary before the next call. All calls do now (IRIntfDestReady).
