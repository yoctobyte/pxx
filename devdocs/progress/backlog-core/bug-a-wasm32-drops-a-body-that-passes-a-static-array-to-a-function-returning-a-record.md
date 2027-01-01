---
slug: bug-a-wasm32-drops-a-body-that-passes-a-static-array-to-a-function-returning-a-record
title: "wasm32 drops a body: a static array of records passed open to a function that returns a record"
track: A
type: bug
prio: 35
status: backlog
owner: ""
created: 2027-01-01
found-by: pxx nilpy
tags: [wasm32]
blocked-by: []
summary: "'slot  has no wasm value type': the body becomes unreachable and the program traps. Reached by big integers of Nil Python (BFromWordsLong), and two bodies of pyeval are dropped for a string read through a cast pointer."
---

```pascal
type R = record neg: Boolean; l: array of Int64; end;
function K(n: Integer; var q: array of R; var np: Integer): R;
begin K.neg := n > 1; Inc(np); end;
function J(n: Integer): R;
var pw: array[0..3] of R; np: Integer;
begin np := 0; J := K(n, pw, np); end;
begin writeln(J(3).neg); end.
```

`J - slot  has no wasm value type`. In a Nil Python program for wasm32 the
compiler also reports:

- `PyBindHostKwArgs - string operand of type Int64`, `=` on strings, value of
  type Int64 assigned to a managed string (`PRttiStr(NativeInt(pk[i]))^ = 'x'`):
  keyword arguments to a method found at run time trap;
- `PyRaiseMissing`, the same.

And `import operator` with `operator.neg(3)` stops with
`error: wasm: too many exports`.
