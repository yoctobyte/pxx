---
summary: "a file-scope integer table with `sizeof(struct { ... })` in it was all zero"
type: bug
prio: 45
track: C
---

# a file-scope integer table with `sizeof(struct { ... })` in it was all zero

**Status: fixed 2026-12-24 (dupwt).** The flat-list scan stopped at the type's brace and the list was skipped. The
scan steps over a type body now, and an ordinal list it still does not know goes
to the general walker instead of being dropped.
