---
summary: "p := @o.M with p a Pointer stored Code and Data, sixteen bytes over eight"
type: bug
prio: 65
track: P
---

# p := @o.M with p a Pointer stored Code and Data, sixteen bytes over eight

**Status: fixed 2026-12-25 (dupwt).** A plain pointer takes Code alone. A nested routine that captures needs a type `is nested`, which is said now.
