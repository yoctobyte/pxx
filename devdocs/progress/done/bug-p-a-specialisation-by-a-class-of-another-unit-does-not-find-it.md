---
summary: "TDictionary<string, TStringList> did not compile: TStringList is not visible in the unit of the template"
type: bug
prio: 70
track: P
---

# TDictionary<string, TStringList> did not compile: TStringList is not visible in the unit of the template

**Status: fixed 2026-12-25 (dupwt).** The body also sees what the unit that wrote the specialization sees.
