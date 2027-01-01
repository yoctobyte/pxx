---
summary: "m[0] := m[1] for rows of Variants shared the strings uncounted"
type: bug
prio: 80
track: P
status: done
---
# A copy of a row of Variants does not count its strings

`IRManagedArrayCopy` passed element size 0 for Variants, which the walks skip.

In v458 and before. Fixed 2027-01-01. Tests: `test/test_copies_of_rows_of_variants.pas` (compared with fpc).
