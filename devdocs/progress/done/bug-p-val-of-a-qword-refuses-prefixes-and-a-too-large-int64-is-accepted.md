---
summary: "Val into a QWord refused $FF; Val of 9223372036854775808 into an Int64 gave code 0; -1 into an unsigned type was accepted"
type: bug
prio: 55
track: P
---

# Val into a QWord refused $FF; Val of 9223372036854775808 into an Int64 gave code 0; -1 into an unsigned type was accepted

**Status: fixed 2026-12-25 (dupwt).** One scanner, ValScan. StrToQWord takes the prefixes too and refuses numbers above its range.
