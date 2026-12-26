---
summary: "(p + 1)[0] read eight bytes for an Integer, two for a Char, and a record element had no fields; silent"
type: bug
prio: 85
track: P
---

# (p + 1)[0] read eight bytes for an Integer, two for a Char, and a record element had no fields; silent

**Status: fixed 2026-12-25 (dupwt).** A sum in parentheses now goes through ParseCastPostfixSuffix, the walker of the pointer casts.
