---
summary: "TypeInfo(IFoo) was a tkClass, TypeInfo(Integer) was named Integer, TypeInfo(TDateTime) = TypeInfo(Double), Kind printed a number"
type: bug
prio: 55
track: P
---

# TypeInfo(IFoo) was a tkClass, TypeInfo(Integer) was named Integer, TypeInfo(TDateTime) = TypeInfo(Double), Kind printed a number

**Status: fixed 2026-12-25 (dupwt).** tkInterface and tkInterfaceRaw; LongInt; TDateTime, TDate, TTime and NativeInt have type info of their own; PtrInt is Int64; TTypeInfo.Kind is a TTypeKind. GetPropList lists a property declared again once.
