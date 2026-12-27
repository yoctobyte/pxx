---
summary: "CP_UTF8, fmClosed, varInteger, SarLongint, ReadBarrier, IsConsole, PGuid... needed a unit"
type: bug
prio: 35
track: P
---

# CP_UTF8, fmClosed, varInteger, SarLongint, ReadBarrier, IsConsole, PGuid... needed a unit

**Status: fixed 2026-12-27 (dupwt).** Unit sysnames, loaded when a program or unit uses one of the names and does not declare it. Not there: TVarData (our Variant is laid out differently), memory managers, get_caller_addr.
