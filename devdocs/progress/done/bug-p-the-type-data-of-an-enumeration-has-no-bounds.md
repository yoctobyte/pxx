---
summary: "GetTypeData(TypeInfo(TEnum))^.MaxValue read the name table as numbers: 0 and an address"
type: bug
prio: 70
track: P
---

# GetTypeData(TypeInfo(TEnum))^.MaxValue read the name table as numbers: 0 and an address

**Status: fixed 2026-12-25 (dupwt).** The header of an enumeration has a fourth word, its TTypeData, in programs that use typinfo.
