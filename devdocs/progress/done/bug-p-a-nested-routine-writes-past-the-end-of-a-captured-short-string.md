---
summary: "A nested routine knew a captured variable by its kind only: string[N] without N, no enumeration, no rows"
type: bug
prio: 90
track: P
status: done
---
# A nested routine writes past the end of a captured short string

`s := s + 'abcdefgh'` in a nested routine, s a `string[7]` of the outer one, stored nine
characters. Arrays of string[N] were laid out wrongly, captured enumerations printed as
numbers, `array of array[5..6] of Integer` lost its rows and `array[1..2] of array of T`
its inner dimension (refused). The lifted parameter now gets all the symbol says
(`SaveCapShape`, `LoadCapShape`).

In v458 and before. Fixed 2027-01-01. Tests: `test/test_nested_routines_keep_the_type_of_a_captured_variable.pas`, `test/test_nested_routines_with_captured_arrays_of_arrays.pas` (compared with fpc).
