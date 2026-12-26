---
summary: "F(o.ClassType) runs F(p: PRec) where F(c: TClass) also exists"
type: bug
prio: 25
track: P
---

# F(o.ClassType) runs F(p: PRec) where F(c: TClass) also exists

The node of ClassType says nothing about what it points to. A class name and a TClass variable are right.

Done 2026-12-26 with bug-p-an-untyped-pointer-runs-the-tclass-overload.
