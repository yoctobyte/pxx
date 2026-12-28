---
summary: "At -O3 a small function called as a statement did not run"
type: bug
prio: 80
track: P
---

# At -O3 a small function called as a statement did not run

**Status: done 2026-12-28 (dupwt).** The inliner put the expression of the body in place of the call. An operator is no statement root, so with `Result := G(x) >= 0` the call to G was never emitted, on every target. IRDropManagedResult now stores such a value in a temporary, for every statement position (if, loops, with, try). 36 result shapes tested at -O0, -O2 and -O3.
