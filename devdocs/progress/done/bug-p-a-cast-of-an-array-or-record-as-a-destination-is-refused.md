---
summary: "LongInt(w) := x over an array or record of the same size, and Double(b) := 1.0, were refused"
type: bug
prio: 50
track: P
---

# LongInt(w) := x over an array or record of the same size, and Double(b) := 1.0, were refused

**Status: fixed 2026-12-25 (dupwt).** CastTargetBytes knows the size of a whole array or record; the real types may begin a statement.
