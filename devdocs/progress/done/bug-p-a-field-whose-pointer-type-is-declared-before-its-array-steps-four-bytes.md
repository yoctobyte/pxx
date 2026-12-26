---
summary: "PA = ^TA; TA = array[0..9] of Byte; a class or record field F: PA in the same type section: F^[3] read and wrote byte 12, silently, for every element type"
type: bug
prio: 98
track: P
---

# PA = ^TA; TA = array[0..9] of Byte; a class or record field F: PA in the same type section: F^[3] read and wrote byte 12, silently, for every element type

**Status: fixed 2026-12-25 (dupwt).** ResolvePendingPointerAliases repaired the alias when the array became known, and copied it to fields and array types only when the pointee was a record. All pointees now, and class variables too. Still open: a field `G: ^PA` with PA itself unresolved is refused.
