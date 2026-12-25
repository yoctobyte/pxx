---
summary: "c.Name.Length printed the bytes of the string when Name is a method"
type: bug
prio: 90
track: P
---

# c.Name.Length printed the bytes of the string when Name is a method

**Status: fixed 2026-12-25 (dupwt).** The selector loop asked for a helper on fields and elements, not on calls.
