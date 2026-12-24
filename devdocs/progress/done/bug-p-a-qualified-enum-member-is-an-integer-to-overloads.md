---
summary: "`E.Two` picked the Integer overload where a bare `Two` picked the enum one"
type: bug
prio: 50
track: P
---

# `E.Two` picked the Integer overload where a bare `Two` picked the enum one

**Status: fixed 2026-12-24 (dupwt).** The qualified arm built an integer literal without the enum identity. Test: test/test_a_qualified_enum_member_picks_its_overload.pas.
