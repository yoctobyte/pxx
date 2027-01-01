---
summary: "P(d) with P(x: array of TRows) copied with the wrong shape; dispose of a pointer to a two-dimensional array of dynamic arrays freed nothing"
type: bug
prio: 50
track: P
status: done
---
# Nested arrays passed by value leak their innermost elements

The copy made for a by-value `array of T`, T an array of rows of strings,
took the row for the element. `dispose(p)` with p a pointer to
`array[0..1] of array[0..1] of TDyn` did not release the elements.

Fixed 2027-01-01. Test: `test/test_heap_balance_of_nested_arrays.pas` (compared with fpc).
