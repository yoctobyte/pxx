---
summary: "Generics.Collections had no TArrayHelper<T> (Sort, BinarySearch); GetEnumName of Boolean was empty"
type: feature
prio: 40
track: P
---

# TArrayHelper<T>

**Status: done 2026-12-25 (dupwt).** TCustomArrayHelper<T>, TArrayHelper<T> and
TBinarySearchResult with fpc's overloads and results (own code).

TypInfo: GetEnumName, GetEnumValue and GetEnumNameCount answer for Boolean.
TypeInfo(ByteBool) still calls itself ShortInt.
