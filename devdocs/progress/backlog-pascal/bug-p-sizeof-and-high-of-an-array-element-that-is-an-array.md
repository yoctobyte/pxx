---
slug: bug-p-sizeof-and-high-of-an-array-element-that-is-an-array
track: P
prio: 60
type: bug
blocked-by: []
created: 2026-12-23
owner: frank-user
summary: "Silently wrong sizes: with `d: array of array[0..4] of Word`, SizeOf(d[1]) is 2 (fpc 10); with `v: array[1..4] of array of T`, SizeOf(v) is 16 (fpc 32); with `h: array of array[0..1,0..2] of LongInt`, High(h[0]) is 5 (fpc 1). SizeOf(d[1][2]) and SizeOf(k[1].a) are refused."
status: backlog
---

# SizeOf and High of an array element that is itself an array

The name path of SizeOf (pasparser_expr.inc) answers the innermost element's
size for a subscripted array, and accepts one subscript only. Such a size goes
into Move, FillChar and GetMem. Found with a table of 33 shapes against fpc
3.2.2 (2026-12-23).
