---
summary: "TStrings.LoadFromStream over a stream without a size gave nothing"
type: bug
prio: 40
track: P
---

# TStrings.LoadFromStream over a stream without a size gave nothing

**Status: fixed 2026-12-28 (dupwt).** It asked for Size. Now it reads until nothing comes, as in fpc.
