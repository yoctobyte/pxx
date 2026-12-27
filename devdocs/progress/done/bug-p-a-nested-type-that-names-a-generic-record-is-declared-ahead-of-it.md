---
summary: "class type S = TRec<string>; var L: TList<S>: unknown type"
type: bug
prio: 55
track: P
---

# class type S = TRec<string>; var L: TList<S>: unknown type

**Status: fixed 2026-12-27 (dupwt).** The lifted declaration goes in front of the class it came from.
