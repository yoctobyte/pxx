---
summary: "WriteLn(StrEnd(buf) - buf) crashed; a field or a row in place of buf gave garbage"
type: bug
prio: 75
track: P
---

# WriteLn(StrEnd(buf) - buf) crashed; a field or a row in place of buf gave garbage

**Status: fixed 2026-12-25 (dupwt).** CharArraysToPointers turns the array into the pointer PChar(buf) is, also for buf + n.
