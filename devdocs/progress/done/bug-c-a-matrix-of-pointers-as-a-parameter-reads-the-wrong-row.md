---
summary: "`char *a[2][3]` as a parameter was a char**"
type: bug
prio: 60
track: C
---

# `char *a[2][3]` as a parameter was a char**

**Status: done 2026-12-28 (dupwt).** a[1][2] read a[0][2] and `a[1]` was an element. It is a pointer to a row of pointers now; an element that is itself a pointer to a pointer goes by the run-time-bound way, which keeps the whole chain.
