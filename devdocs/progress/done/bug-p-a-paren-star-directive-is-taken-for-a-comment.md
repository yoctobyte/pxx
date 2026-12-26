---
summary: "(*$ifdef X*) and every other (*$...*) was skipped as a comment, so both arms compiled"
type: bug
prio: 80
track: P
---

# (*$ifdef X*) and every other (*$...*) was skipped as a comment, so both arms compiled

**Status: fixed 2026-12-25 (dupwt).** ExpandIncludes rewrites it to the brace form at the same width.
