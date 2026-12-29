---
summary: "`printf("%zu %d", _Alignof(double), 7)` printed the 7 wrong on 32-bit targets"
type: bug
prio: 45
track: C
---

# `printf("%zu %d", _Alignof(double), 7)` printed the 7 wrong on 32-bit targets

**Status: done 2026-12-29 (dupwt).** The result had a 64-bit type; it is a size_t now.
