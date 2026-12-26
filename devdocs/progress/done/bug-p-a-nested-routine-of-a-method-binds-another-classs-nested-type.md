---
summary: "A nested routine in TB.Go took TN of TA, silently"
type: bug
prio: 85
track: P
---

# A nested routine in TB.Go took TN of TA, silently

**Status: fixed 2026-12-25 (dupwt).** A lifted routine is parsed at top level and did not know its class. LiftedScopeCi carries it.
