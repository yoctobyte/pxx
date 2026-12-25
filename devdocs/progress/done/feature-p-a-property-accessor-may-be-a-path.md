---
summary: "property X: T read FP.X write FL[1] was refused"
type: feature
prio: 50
track: P
---

# A property accessor may be a path

**Status: fixed 2026-12-25 (dupwt).** `read FP.X`, `write FL[1]`, `read FA[2].Y`, in classes and in advanced
records. The path becomes a hidden field at the summed offset, in a record of
its own per class, so it changes no layout and is not found by name.
