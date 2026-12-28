---
summary: "Two indexed properties whose accessors are overloads of one name both called the first"
type: bug
prio: 55
track: P
---

# Two indexed properties whose accessors are overloads of one name both called the first

**Status: done 2026-12-28 (dupwt).** `property A[const k: string]: string read GetItem` beside `property B[i: Integer]: string read GetItem`: B passed the number as a string, a crash. A property row now remembers the number and the kinds of its index parameters (UPropIdxCnt, UPropIdxSig) and FindPropMeth matches them.
