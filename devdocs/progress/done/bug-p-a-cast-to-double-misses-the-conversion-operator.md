---
summary: "v := Double(i) stored garbage where v has a user-defined conversion from Double"
type: bug
prio: 80
track: P
---

# v := Double(i) stored garbage where v has a user-defined conversion from Double

**Status: fixed 2026-12-25 (dupwt).** Hidden temporaries kept the record name of the type parsed last.
