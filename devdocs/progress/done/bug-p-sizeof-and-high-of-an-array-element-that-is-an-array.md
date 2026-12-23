---
slug: bug-p-sizeof-and-high-of-an-array-element-that-is-an-array
track: P
prio: 60
type: bug
blocked-by: []
created: 2026-12-23
owner: frank-user
summary: "Silently wrong sizes: with `d: array of array[0..4] of Word`, SizeOf(d[1]) is 2 (fpc 10); with `v: array[1..4] of array of T`, SizeOf(v) is 16 (fpc 32); with `h: array of array[0..1,0..2] of LongInt`, High(h[0]) is 5 (fpc 1). SizeOf(d[1][2]) and SizeOf(k[1].a) are refused."
status: done
---

# SizeOf and High of an array element that is itself an array

The name path of SizeOf (pasparser_expr.inc) answers the innermost element's
size for a subscripted array, and accepts one subscript only. Such a size goes
into Move, FillChar and GetMem. Found with a table of 33 shapes against fpc
3.2.2 (2026-12-23).

## Done 2026-12-23

SizeOf, Low, High and Length answer for the array that is named, checked against
fpc 3.2.2 on about 200 shapes (variables, fields, pointers, parameters, rows).
Fixed on the way, all silent before:

- an array element with two or more dimensions (`array of array[1..2, 3..5]`)
  overlapped its neighbours; the same for fixed arrays in fixed arrays as fields;
- Copy, Delete, Insert and Concat of an array of rows moved one scalar per row;
- a fixed array of rows given to `array of <row>` had no length;
- a fixed array over 64 KB given to an open array had its length in bytes;
- Low and High of a fixed-array parameter ignored its low bound;
- a by-value `array of <string, record, set, string[N]>` changed the caller's
  array, and a fixed array of strings lost its strings (freed in the callee).

Tests test_a_dynamic_array_of_multi_dimensional_rows and
test_a_by_value_open_array_is_the_callees_own.
Not done: High of an array field indexed by an enum or char prints a number;
`rows := [r, r]` is refused with a message.
