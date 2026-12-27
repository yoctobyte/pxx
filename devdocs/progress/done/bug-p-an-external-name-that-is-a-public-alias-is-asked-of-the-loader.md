---
summary: "external name X beside [public, alias: X] of the same program; md5 of fpc is written so"
type: bug
prio: 35
track: P
---

# external name X beside [public, alias: X] of the same program; md5 of fpc is written so

**Status: fixed 2026-12-27 (dupwt).** The calls and addresses go to the routine with the alias. The alias must stand in the same source file as the external, or in a unit parsed before it.
