---
summary: "A scoped enum could not have members True and False"
type: bug
prio: 35
track: P
---

# A scoped enum could not have members True and False

**Status: fixed 2026-12-24 (dupwt).** Both are keyword tokens here; after the dot and in the declaration they are names. Test: test/test_scoped_enum_members_true_and_false.pas.
