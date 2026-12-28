---
summary: "p - u with an untyped pointer counted elements"
type: bug
prio: 45
track: P
---

# p - u with an untyped pointer counted elements

**Status: fixed 2026-12-28 (dupwt).** fpc counts bytes, and @x is untyped without {$T+}. A program with a {$T+} anywhere keeps elements for @x.
