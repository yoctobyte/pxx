---
summary: "High(a) and Length(a) of an open array in a nested routine gave 999 and 1000; for-in crashed"
type: bug
prio: 95
track: P
---

# High(a) and Length(a) of an open array in a nested routine gave 999 and 1000; for-in crashed

**Status: fixed 2026-12-27 (dupwt).** It was captured as a fixed array of the placeholder length. It is captured as
an open array now, which knows its length.

A regression: the published compiler (1c111634b8) answers right.
