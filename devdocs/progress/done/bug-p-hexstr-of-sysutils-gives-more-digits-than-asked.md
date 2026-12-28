---
summary: "HexStr(255, 1) gave FF when SysUtils is used"
type: bug
prio: 25
track: P
---

# HexStr(255, 1) gave FF when SysUtils is used

**Status: done 2026-12-28 (dupwt).** It was IntToHex. HexStr of a pointer is there too.
