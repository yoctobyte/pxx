---
summary: "_Generic(f()) with `static long long f(void) { return 1; }` chose long"
type: bug
prio: 45
track: C
---

# _Generic(f()) with `static long long f(void) { return 1; }` chose long

**Status: done 2026-12-29 (dupwt).** The literal the call folds to carries the declared rank now. `f() + 0` still loses it. Since e5bc25c5d0; Track T run 61.
