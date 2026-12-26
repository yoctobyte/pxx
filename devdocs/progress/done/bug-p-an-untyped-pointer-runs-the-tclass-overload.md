---
summary: "F(@r) and F(p) ran F(c: TClass) beside F(p: PRec), silently; GetPropList(TypeInfo(T), l) answered 0"
type: bug
prio: 85
track: P
---

# F(@r) and F(p) ran F(c: TClass) beside F(p: PRec), silently; GetPropList(TypeInfo(T), l) answered 0

**Status: fixed 2026-12-25 (dupwt).** An untyped pointer is no class reference and ranks TClass last. ClassType, ClassParent and TClass(p) are known to be class references, which also closes bug-p-class-type-does-not-prefer-a-tclass-overload.
