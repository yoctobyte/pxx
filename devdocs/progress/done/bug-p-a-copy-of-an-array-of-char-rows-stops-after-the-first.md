---
summary: "e := d[i] and for e in d, the element an array of arrays of Char, copied the first row and cleared the rest"
type: bug
prio: 75
track: P
status: done
---
# A copy of an array of Char rows stops after the first

`ASTCharArrayCap` took a variable of a two-dimensional array of Char for a string.
Found with random programs (seed 5068).

In v458 and before. Fixed 2027-01-01. Tests: `test/test_copies_of_arrays_of_char_rows.pas`, `test/test_for_in_over_char_rows.pas` (compared with fpc).
