---
summary: "the older `name: value` member designators were refused"
type: bug
prio: 35
track: C
---

# the older `name: value` member designators were refused

**Status: fixed 2026-12-24 (dupwt).** `{ b: 2, a: 1 }` said "undeclared identifier b". The record walker takes both
spellings.
