---
summary: "with r do WriteLn(Date) printed the date of today, silently, and Date := 2 was refused"
type: bug
prio: 90
track: P
---

# with r do WriteLn(Date) printed the date of today, silently, and Date := 2 was refused

**Status: fixed 2026-12-25 (dupwt).** WithScopeTakesName answers for the innermost scope at every routine lookup, Insert and Delete among them.
