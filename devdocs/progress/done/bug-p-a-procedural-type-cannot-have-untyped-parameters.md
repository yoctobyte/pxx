---
summary: "TCmp = function(const a, b): Integer was a syntax error"
type: bug
prio: 75
track: P
---

# TCmp = function(const a, b): Integer was a syntax error

**Status: fixed 2026-12-25 (dupwt).** ParseProcTypeSignature was the one of the four parameter parsers without the untyped form.
