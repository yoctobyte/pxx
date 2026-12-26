---
summary: "r.Names[i] := r.Names[i] + c, or P(r.Names[i]) with a var parameter, treated the handle of the array as a string: a crash or a wrong array when it was shared"
type: bug
prio: 85
track: P
---

# r.Names[i] := r.Names[i] + c, or P(r.Names[i]) with a var parameter, treated the handle of the array as a string: a crash or a wrong array when it was shared

**Status: fixed 2026-12-25 (dupwt).** IRStrUniqueForByRefElem leaves an array base alone; an array has its element kind.
