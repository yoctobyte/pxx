---
slug: bug-c-aligned-65536-and-up-was-dropped
track: C
prio: 50
type: bug
status: done
created: 2026-12-23
owner: claude-dupwt
summary: "`aligned(N)` with N of 65536 or more was ignored"
---

# `aligned(N)` with N of 65536 or more was ignored

CAttrAlignValues keeps the alignment in 16 bits next to other attributes:
65536 set the next flag and 131072 a section number. Such values are stored as
their exponent now (CAttrAlignEncode, CAttrAlignOf). Test c_aligned_64k_and_up.
