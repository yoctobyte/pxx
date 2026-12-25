---
summary: "a local `array[0..1] of TDyn` and a local `d: TDyn = (...)` leak on every call"
type: bug
prio: 75
track: A
---

# Two leaks of dynamic arrays held by a routine

Measured 2026-12-25 (dupwt), published compiler too, RSS over 200000 calls:

- `var a: array[0..1] of TDyn` whose elements are set: about 140 bytes per call and element. ScopeExitReleaseAction leaves out
  an array with SymElemDynDepth > 0, so nothing is released. PXXArrayReleaseImmediate could take a kind 2 (element = handle, with
  the dynamic array's descriptor), but first every store must retain: `b := a` of two such arrays, a value parameter, a result.
- `var d: TDyn = ('a', 'b')` in a routine: the same amount per call.

Beside it: a function RESULT of such a type is refused (`Result[0][1] := s` -- cannot assign AnsiString to Char), and
`array of TW` with `TW = array[0..1] of TA` is refused as "array of <fixed array of managed elements>".

**Status: fixed 2026-12-25 (dupwt).** An element of such an array is described as a one-field record (HandleElemRec), so the record copy, retain and release serve it on every target. `b := a` crashed before; results, value parameters, rows and `array[0..1] of TW` work. A local initialiser empties its list temp after the store. Left: an open array PARAMETER of managed rows is refused.
