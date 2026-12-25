---
summary: "F(p: PFoo) and F(p: PBar) were one routine: every call ran the later body, silently"
type: bug
prio: 95
track: P
---

# F(p: PFoo) and F(p: PBar) were one routine: every call ran the later body, silently

**Status: fixed 2026-12-25 (dupwt).** The record pointed to is part of the signature and of the ranking.
