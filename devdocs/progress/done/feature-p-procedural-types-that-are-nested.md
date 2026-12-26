---
summary: "type TF = function(x: Integer): Integer is nested;"
type: feature
prio: 25
track: P
---

# Procedural types `is nested`

`{$modeswitch nestedprocvars}` lets `@Add` of a nested routine that reads its
parent's variables be passed on. pxx refuses the type (`expected 'begin' before
'is'`), and `@Add` of a routine with captures at the capture list.

A nested routine is lifted to top level with one leading by-reference parameter
per captured variable, so its address alone cannot be called. A value of the
type can be a method pointer's pair: Code = a thunk per nested routine, Data =
a hidden local of the parent holding the captured addresses. The thunk loads
them and calls the lifted routine. The value dies with the parent, as in fpc.

Not used by fpc's own rtl-objpas and fcl-base (searched 2026-12-25).

Done in batch 211. `is nested` types are a {Code, Data} pair as method pointers are; Data is the frame of captured addresses. Left: bug-p-a-global-routine-for-a-nested-procedural-type.
