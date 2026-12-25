---
summary: "c.F(obj) with F(o: TObject) beside F(p: PRec) ran the pointer version, silently"
type: bug
prio: 95
track: P
---

# c.F(obj) with F(o: TObject) beside F(p: PRec) ran the pointer version, silently

**Status: fixed 2026-12-25 (dupwt).** TObject is in no parent chain; the ranker called it unrelated.
