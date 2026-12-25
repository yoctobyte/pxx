---
summary: "Length(g[0]), Length(r.A), Length(p^) of an array of Char answered 1"
type: bug
prio: 85
track: P
---

# Length(g[0]), Length(r.A), Length(p^) of an array of Char answered 1

**Status: fixed 2026-12-25 (dupwt).** Length folds a Char to 1, and an array's node has its element's kind. Only a
plain variable was asked whether it is an array. Silent, all targets.
