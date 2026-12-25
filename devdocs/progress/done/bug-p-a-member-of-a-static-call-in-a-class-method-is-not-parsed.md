---
summary: "Mk(1).Clone in a static method, and TA.Prop.Method, stopped at the dot"
type: bug
prio: 70
track: P
---

# Mk(1).Clone in a static method, and TA.Prop.Method, stopped at the dot

**Status: fixed 2026-12-25 (dupwt).** Both arms built the call and returned without reading what follows it.
CallResultSuffixed reads it for both.
