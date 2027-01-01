---
summary: "om(c[1]), om(f) and oc(p^[0..1]) are refused for an open array of rows when the rows hold strings, or for a slice through a pointer"
type: bug
prio: 35
track: P
status: backlog
---
# A plane of string rows is refused for an open array

With `M = array[1..2] of string; MM = array[1..2] of M; M3 = array[0..1] of MM` and
`procedure om(x: array of M)`, `om(c[1])` (c: M3) and `om(f)` (f returning MM) give "no
overload of om matches these arguments"; fpc accepts them. So is `oc(p^[0..1])`, a slice of an
array of rows behind a pointer. Plain numbers work. `MatchArgFlat` is filled from
`NodeArrShape`, which answers for neither an index nor a call; the codegen half is the
`RecIsRowWrap` arm of `OpenArraySourceInfo`.
