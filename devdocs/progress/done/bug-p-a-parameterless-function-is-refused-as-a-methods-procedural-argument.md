---
summary: "Mode delphi: obj.P(F) and P(obj.F) with a function without parameters were refused; with a function that returns an object, or through an interface, the call crashed"
type: bug
prio: 80
track: P
---

# Mode delphi: obj.P(F) and P(obj.F) with a function without parameters were refused; with a function that returns an object, or through an interface, the call crashed

**Status: fixed 2026-12-25 (dupwt).** BareCallRoutine names the routine of such a call, RoutineFitsParam compares it with the parameter, and IRLowerCallArg passes the routine. SetParamSigAlias records the signature at the declaration: an interface method had none.
