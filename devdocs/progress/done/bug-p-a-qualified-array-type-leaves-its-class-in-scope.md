---
summary: "var x: TA.TArr; s: TAmt gave s the TAmt of TA, silently"
type: bug
prio: 85
track: P
---

# var x: TA.TArr; s: TAmt gave s the TAmt of TA, silently

**Status: fixed 2026-12-25 (dupwt).** EatQualifiedArrayTypePrefix did not restore the qualifier.
