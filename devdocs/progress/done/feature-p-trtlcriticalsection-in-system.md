---
summary: "TRTLCriticalSection and its routines needed SyncObjs"
type: feature
prio: 35
track: P
---

# TRTLCriticalSection and its routines needed SyncObjs

**Status: fixed 2026-12-27 (dupwt).** They live in the unit critsect, which a program that names the type gets
without asking. TTextRec is still missing.
