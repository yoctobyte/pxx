---
summary: "F()^.Count.ToString was read as F()^.Count: a member behind a number became a field at offset 0, without a message"
type: bug
prio: 70
track: P
---

# F()^.Count.ToString was read as F()^.Count: a member behind a number became a field at offset 0, without a message

**Status: fixed 2026-12-25 (dupwt).** ParseCastPostfixSuffix asks TypeHelperOnValue, and refuses a member the type has not.
