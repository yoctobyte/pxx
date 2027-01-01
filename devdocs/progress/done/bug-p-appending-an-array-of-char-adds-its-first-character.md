---
summary: "s := s + a with a an array of Char added one character when a was a field, an element or behind a pointer; a function returning an array of Char gave garbage as text"
type: bug
prio: 85
track: P
status: done
---
# Appending an array of Char adds its first character

`s := s + r.f`, `s := s + p^`, `s := s + a[1]` with `array[0..9] of Char` on the right added only
the first character, silently. The append in place asked only for the kind of the node, and that
is the kind of the elements.

A function (also a method or a function pointer) that returns an `array of Char` with fixed
bounds gave garbage in a sum, in `s := f`, in `s := f()` through a pointer and in comparisons,
and was refused as an argument for a string parameter.

In v458 and before. Found by random string programs compared with fpc, 2027-01-01. Tests:
`test_arrays_of_char_in_sums`, `test_function_results_that_are_arrays_of_char`.
