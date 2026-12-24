---
summary: "r.t[2][3] := c, with t: array of string[N] in a record, wrote seven bytes too far"
type: bug
prio: 60
track: P
---

# r.t[2][3] := c, with t: array of string[N] in a record, wrote seven bytes too far

**Status: fixed 2026-12-24 (dupwt).** The one-byte length prefix was known for a pointer's element and not for a
field's, so the store used the 8-byte prefix.

Test: test_short_strings_in_records_every_path.
