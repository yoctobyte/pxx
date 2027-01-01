---
summary: "LongInt(F), Pointer(F) or TFoo(F), F a function that gives a record, was the address of the result; LongInt(r) did not use an explicit operator that gives Integer"
type: bug
prio: 85
track: P
status: done
---
# A cast of a record result to a number gives its address

`LongInt(F)`, `Char(F)`, `Pointer(F)`, `TObject(F)`, `TSet(F)` with F returning a record of
that size answered with (bits of) the address of the result, silently, on every target. Of a
variable it worked, except as a set, which crashed.

`LongInt(r)` reinterpreted r where the record has `explicit(a: TRec): Integer`: the kinds of
LongInt and Integer differ inside the compiler. `Byte(r)` and `LongWord(r)` never asked for an
operator, and `Integer(r)` looked at the first one declared only.

In v458 and before. Fixed 2027-01-01, compared with fpc. Tests: `test_casts_of_record_*`,
`test_casts_of_records_*`, `test_explicit_operators_and_the_names_of_integer_types`.
