---
summary: "`P([r, q])` for `array of TRec` crashed"
type: bug
prio: 80
track: P
---

# `P([r, q])` for `array of TRec` crashed

**Status: fixed 2026-12-25 (dupwt).** Every open array of records counted as `array of const`, so the list became TVarRec entries. ParamOpenArrayRec tells them apart by the record. One record given to such a parameter is an array of one, as in fpc.
