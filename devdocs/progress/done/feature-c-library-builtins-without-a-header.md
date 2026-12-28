---
summary: "__builtin_ forms of library functions work without their header"
type: feature
prio: 35
track: C
---

# __builtin_ forms of library functions work without their header

**Status: done 2026-12-28 (dupwt).** printf, puts, strstr, realloc, bcopy, powi, clrsb, addc and some 70 more, `__builtin___clear_cache`, and `__builtin_expect_with_probability` as its first argument; `__has_builtin` knows them. Missing: nans, gamma, j0, significand, drem, scalb, classify_type, ffsg, clzg, ctzg, popcountg, the stdc_ ones, LINE, FILE, FUNCTION and cpu_supports.
