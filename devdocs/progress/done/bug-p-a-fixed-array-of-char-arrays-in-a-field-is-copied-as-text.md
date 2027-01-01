---
summary: "r.y := b with y: array[0..1] of array of Char stored text over the handles"
type: bug
prio: 70
track: P
status: done
---
# A fixed array of `array of Char` in a field is copied as text

Such an array in a field, behind a pointer or as a row passed for a character
array, which fpc treats as a string. The assignment left the old contents or crashed.

Fixed 2027-01-01. Test: `test/test_fixed_arrays_of_char_arrays.pas` (compared with fpc).
