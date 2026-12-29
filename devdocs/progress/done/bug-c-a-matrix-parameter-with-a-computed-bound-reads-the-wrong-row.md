---
summary: "`int a[][N]` with N of an enumeration, or `[2 * 3]`, read the wrong element"
type: bug
prio: 65
track: C
---

# `int a[][N]` with N of an enumeration, or `[2 * 3]`, read the wrong element

**Status: done 2026-12-28 (dupwt).** Only a plain literal was taken as the row length; any other bound left it unknown and a[1][2] read a[0][3]. Constant expressions are evaluated now.
