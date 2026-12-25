---
summary: "`MkStrings(n);` with an array result as a statement crashed"
type: bug
prio: 60
track: P
---

# `MkStrings(n);` with an array result as a statement crashed

**Status: fixed 2026-12-25 (dupwt).** The discarded value was stored as one string. The result moves into a typed temp now; an array result given directly to a parameter does too, and is released.
