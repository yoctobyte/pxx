---
summary: "P(s) inside its own class, P virtual with a default argument left out: every argument shifted by one and a crash"
type: bug
prio: 80
track: P
---

# P(s) inside its own class, P virtual with a default argument left out: every argument shifted by one and a crash

**Status: fixed 2026-12-25 (dupwt).** The lowering fills defaults of a plain call only. The two bare-call builders fill them for a virtual one now. The pinned and the published compiler have this. Found with fcl-passrc.
