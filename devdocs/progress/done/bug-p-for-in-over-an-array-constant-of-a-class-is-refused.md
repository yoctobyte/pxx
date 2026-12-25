---
summary: "for x in Tbl with a class constant was refused, and High(Tbl) was garbage"
type: bug
prio: 70
track: P
---

# for x in Tbl with a class constant was refused, and High(Tbl) was garbage

**Status: fixed 2026-12-25 (dupwt).** A bare class constant is a symbol found late; for-in, High and Low ask again.
