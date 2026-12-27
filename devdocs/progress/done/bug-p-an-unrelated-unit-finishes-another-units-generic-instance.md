---
summary: "A unit with a private TDictionary broke every unit parsed after it"
type: bug
prio: 55
track: P
---

# A unit with a private TDictionary broke every unit parsed after it

**Status: fixed 2026-12-27 (dupwt).** The end of each type section completed the nested instances of all specializations so far, also in a unit that cannot see their argument types. Now only the unit of the instance or of the template does.
