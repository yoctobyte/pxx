---
summary: "TArr(F) was IR_UNSUPPORTED"
type: bug
prio: 50
track: P
---

# TArr(F) was IR_UNSUPPORTED

**Status: fixed 2026-12-25 (dupwt).** The cast reinterprets storage in place, and a call has none. F already gives
a dynamic array, so the cast is the result itself.
