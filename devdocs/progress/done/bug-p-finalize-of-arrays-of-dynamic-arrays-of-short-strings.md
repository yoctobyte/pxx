---
summary: "Pascal: Finalize of `array[1..3] of array[5..7] of array of string[7]` kept the pointers, so their next use crashed"
type: bug
prio: 60
track: P
status: done
---
# Finalize of arrays of dynamic arrays of short strings

A fixed array of two or more dimensions whose elements are dynamic arrays of `string[N]` counted as an array of
short strings, which own nothing. `Finalize` left it as it was and a later use released the blocks again.
Found by the random generator (gassign3, seed 454010). Also in v458. Test:
`test_finalize_arrays_of_short_string_arrays`.
