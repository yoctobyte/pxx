---
summary: "path.Length was refused and n.ToString crashed in a function returning a class or record"
type: bug
prio: 90
track: P
---

# path.Length was refused and n.ToString crashed in a function returning a class or record

**Status: fixed 2026-12-25 (dupwt).** The parameter symbol is made after the result type was read and kept its
record id. Reset for numbers, characters and strings.
