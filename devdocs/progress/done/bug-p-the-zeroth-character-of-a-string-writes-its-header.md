---
summary: "s[0] := Chr(n) on a string wrote into its header"
type: bug
prio: 70
track: P
---

# s[0] := Chr(n) on a string wrote into its header

**Status: fixed 2026-12-25 (dupwt).** It is the length byte: a read gives Length and 255, a write sets the length.

Limit: a plain string is always an AnsiString here, so characters written
before the length is set (`F[i] := c; .. F[0] := Chr(n)` on an empty string)
have no room, where fpc's ShortString has 255. Set the length first.
