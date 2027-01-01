---
summary: "for s in a, a an array of sets, was taken for a loop over the members of a set"
type: bug
prio: 50
track: P
status: done
---
# for-in over an array of sets is refused

Refused at compile time.

In v458 and before. Fixed 2027-01-01. Tests: `test/test_for_in_over_arrays_of_sets.pas` (compared with fpc).
