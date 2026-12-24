---
summary: "`PShortString` read an 8-byte length: `Length(PShortString(p)^)` was 122511465736197"
type: bug
prio: 85
track: P
---

# `PShortString` read an 8-byte length: `Length(PShortString(p)^)` was 122511465736197

**Status: fixed 2026-12-24 (dupwt).** Silent. ShortString went to the one-byte prefix in fd186a975 and the pointer name
did not. A declared `^ShortString` was right. `@PShortString(p)^[1]` was refused as
an undefined variable.

Tests: test_pshortstring_cast, test_pshortstring_uses.
