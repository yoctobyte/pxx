---
summary: "P(r.N) ran P(i: Integer) beside P(const a: array of Integer), silently; methods did so for variables too"
type: bug
prio: 95
track: P
---

# P(r.N) ran P(i: Integer) beside P(const a: array of Integer), silently; methods did so for variables too

**Status: fixed 2026-12-25 (dupwt).** The channel that refuses an array at a scalar parameter knew variables and calls only. It knows fields, rows, p^, Copy, Concat and method results, and the method chooser asks it.
