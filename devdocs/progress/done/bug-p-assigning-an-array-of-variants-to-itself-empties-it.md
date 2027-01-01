---
summary: "a := a (or the same array through two var parameters) left every Variant empty and leaked"
type: bug
prio: 75
track: P
status: done
---
# Assigning an array of Variants to itself empties it

The release walk cleared the slots that the copy read next. It releases the payload
only now, as for the other element kinds.

In v458 and before. Fixed 2027-01-01. Tests: `test/test_arrays_and_records_assigned_to_themselves.pas` (compared with fpc).
