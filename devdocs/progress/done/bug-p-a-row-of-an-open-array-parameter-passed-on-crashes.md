---
summary: "f(x[i]) with x: array of TRow, a fixed array, passed the bytes of the row as its address"
type: bug
prio: 80
track: P
status: done
---
# A row of an open array parameter passed on crashes

`StaticArraySourceInfo` knew `d[i]` of a dynamic array only. Every element type was
affected; as a string, such a row of Char was its first character.

In v458 and before. Fixed 2027-01-01. Tests: `test/test_a_row_of_an_open_array_passed_on.pas`, `test/test_a_char_row_of_an_open_array_is_a_string.pas` (compared with fpc).
