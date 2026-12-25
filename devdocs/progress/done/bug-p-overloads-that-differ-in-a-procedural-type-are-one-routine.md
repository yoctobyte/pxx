---
summary: "E(x: TNotify) and E(x: TNotify2) were taken for one routine; the last body ran for both, with only a warning"
type: bug
prio: 65
track: P
---

# Overloads that differ in a procedural type were one routine

**Status: fixed 2026-12-25 (dupwt).** `procedure E(x: M1); overload` and
`procedure E(x: M2); overload` with two procedural types of different
signatures matched each other as declarations, so the second body replaced the
first (a "duplicate definition" warning was all) and a call through the wrong
one passed the wrong arguments. TStrings.ForEach is declared that way.

A parameter's procedural type is now part of what tells two overloads apart,
and a call picks by the signature of the argument: a variable, `@Routine`, or
`@Obj.Method`. `@Routine` of an overloaded routine is not decided by signature.
