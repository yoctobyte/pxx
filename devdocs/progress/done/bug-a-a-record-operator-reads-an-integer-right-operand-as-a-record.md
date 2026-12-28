---
track: A
prio: 70
type: bug
status: done
owner: "claude-cxx"
created: 2026-12-28
found-by: docs review (docs/library/more-units.md says this does not compile)
blocked-by: []
tags: [operators, records, silent-wrong-code]
summary: "With `operator * (x, y: TR): TR` in scope, `r * 2` compiles and the operator reads the integer as a TR: wrong values, or a crash when the record holds a dynamic array. FPC refuses it. pin v456 and source cbad90b45d, x86-64."
---

# A record operator reads an integer right operand as a record

```pascal
program w2;
{$mode objfpc}
type TR = record A, B: Integer; end;
operator * (const x, y: TR): TR;
begin Result.A := x.A * y.A; Result.B := x.B * y.B; end;
var r, s: TR;
begin
  r.A := 3; r.B := 5;
  s := r * 2;
  writeln(s.A, ' ', s.B);
end.
```

pxx prints `6 0`. FPC 3.2.2: `Operator is not overloaded: "TR" * "ShortInt"`.

With a dynamic array in the record it dies:

```pascal
program w3;
{$mode objfpc}
type TR = record D: array of Integer; N: Boolean; end;
operator + (const x, y: TR): TR;
begin writeln('y.D length ', Length(y.D)); Result := x; end;
var r, s: TR;
begin
  SetLength(r.D, 1);
  s := r + 4;
end.
```

prints `y.D length ` and stops with a segmentation fault.

In real code: `uses bignum; f := BigFromInt(3); f := f * 2;` prints 0.

The other side is refused correctly: `2 * r` and `r > 2` with `bignum` give
"no operator overload found for record operands". So the lookup finds the
operator by its left operand and does not refuse when the right one cannot be
converted. Related: `decided/decide-operator-table-keyed-on-one-operand-or-two.md`.

Done when both programs are refused, and an operator that does take an integer
on the right (`operator * (x: TR; n: Integer): TR`) still works.

## Fixed

FindOpOverload2 no longer falls back to the left operand's first operator
when the right operand is a number or a string that no operator takes, and
ir.inc refuses `=` / `<>` of a record and a number or a string with no
operator. Tests: test_a_record_operator_refuses_an_integer_it_does_not_take_fail,
test_a_record_operator_refuses_an_integer_beside_a_dynamic_array_fail,
test_a_record_compared_with_an_integer_needs_an_operator_fail,
test_a_record_operator_takes_the_integer_it_declares.
