---
summary: "(p: PPA; q: Integer): p^^[i] read with what the last parameter points at"
type: bug
prio: 70
track: P
---

# (p: PPA; q: Integer): p^^[i] read with what the last parameter points at

**Status: fixed 2026-12-27 (dupwt).** What a pointer points at, when that is a pointer type itself, was not kept per parameter.
