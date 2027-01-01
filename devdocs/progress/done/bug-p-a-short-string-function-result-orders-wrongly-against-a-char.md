---
summary: "f < 'v', f returning string[N], compared the address of the result with the character"
type: bug
prio: 85
track: P
status: done
---
# A short string function result orders wrongly against a Char

The Char became a string only beside a `string` or an AnsiString; a result has the kind of
its own. Silent: `<` was always false. An `array of Char` beside such a result was the same.

In v458 and before. Fixed 2027-01-01. Tests: `test/test_short_string_results_ordered_against_a_char.pas`, `test/test_stores_to_short_string_parameters.pas` (compared with fpc).
