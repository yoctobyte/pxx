---
slug: bug-p-length-of-a-row-of-arrays-of-rows-answers-the-inner-row
track: P
prio: 45
type: bug
status: done
created: 2027-01-01
summary: "Length, High and Low of m[1] answered for the innermost row, on master between 9bfe4990cf and this fix"
---

# Length of a row whose elements are arrays of rows

Fixed 2027-01-01. My own change in 9bfe4990cf, never in a pin: a row of a matrix no longer
counted as a dynamic array, and RowElemNode then took it for an element.
Test: test_short_strings_and_rows_behind_pointers.
