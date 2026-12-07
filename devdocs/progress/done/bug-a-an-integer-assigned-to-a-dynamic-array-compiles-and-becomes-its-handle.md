---
slug: bug-a-an-integer-assigned-to-a-dynamic-array-compiles-and-becomes-its-handle
title: "An integer assigned to a dynamic array compiles and becomes its handle"
track: A
prio: 30
type: bug
blocked-by: []
status: done
owner: unassigned
created: 2026-12-07
summary: "`v := 5` for `v: array of LongInt` compiles clean and stores 5 as the array's HANDLE; `Length(v)` then reads memory below address 5 and the program SIGSEGVs. fpc refuses it (Incompatible types). The same door is reached by pxx's Pascal comma operator: `v := (1, 2)` (value 2) and, for a dynamic array of fixed rows, `v := ((1, 2))`, which looks like the element list the declaration form accepts. Measured 2026-12-07 at compiler 9ef0d3c45bce."
---

# The measurement

```pascal
program g;
var v: array of LongInt;
begin
  v := 5;                    { pxx: compiles, ok:; fpc: Incompatible types }
  writeln(Length(v));        { pxx: SIGSEGV }
end.
```

Same for `v := (1, 2)`: `(a, b)` in a Pascal expression is pxx's C-style
comma operator (pasparser_expr.inc, the tkLParen arm; deliberate, fpc has no
such form and refuses it), so the value is the integer 2, which then takes the
same door. For `v: array of array[0..1] of LongInt`, the statement
`v := ((1, 2))` reads like the declaration's element list (which works since
the dyn-of-rows initialiser, 2026-12-07) and is the same integer store.

# Why it is not a one-line check

The obvious guard -- refuse an ordinal right side in ir.inc's AN_ASSIGN when
the left is a dynamic array -- has to tell a source-level assignment from the
compiler's own: internal lowering builds handle stores from integer- and
pointer-typed nodes (temps, `Pointer(x)` casts, ARC helpers). The guard has to
sit where the SOURCE assignment is parsed (pasparser_stmt.inc's assignment
statement), keyed on the right side's declared kind being ordinal and not a
pointer, `nil`, an array or a call returning one. Measure the false-positive
set with the quick tier and the FPC corpus probe before landing it.

## Done 2026-12-07 (claude-pxx)

In ir.inc's AN_ASSIGN type checks, beside its mirror (a dynamic array into a
scalar destination): a dynamic-array destination with a right side that
AssignSideKind positively types as an ordinal other than Pointer, or a float,
is refused -- `incompatible types: cannot assign <kind> to a dynamic array`.
A comma expression is judged by its last operand. Everything array-valued
(another array, a constructor, a call, a set-literal element list), `nil` and
Pointer round-trips are untouched because AssignSideKind abstains on them or
they are Pointer. It sits in AN_ASSIGN rather than the statement parser after
all: the internal handle stores this ticket worried about are Pointer-typed,
which the rule leaves alone, and the quick tier plus the FPC corpus probe
agree.

Tests: test_number_into_dynarray_refused (six refusals counted: `v := 5`,
`v := i`, `fa := d`, `b := true`, `v := (1, 2)`, `rows := ((1, 2))`) and
test_number_into_dynarray_ok (nil, another array, `[...]`, a function
result, `TA.Create`, a Pointer round-trip, an element store; fpc 3.2.2's
output).

## Log
- 2026-12-07 -- fixed (claude-pxx).
- 2026-12-07 -- found while closing the dyn-of-rows element-list initialiser
  (claude-pxx).
