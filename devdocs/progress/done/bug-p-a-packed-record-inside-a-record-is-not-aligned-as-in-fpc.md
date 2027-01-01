---
slug: bug-p-a-packed-record-inside-a-record-is-not-aligned-as-in-fpc
track: P
prio: 60
type: bug
status: done
created: 2027-01-01
summary: "A plain record with a packed record as a field had another size and other offsets than in fpc (v458 too)"
---

# A packed record as a field of a plain record

Fixed 2027-01-01. `record x: Byte; y: TPacked; z: Byte end` with TPacked = packed record a:
LongInt; b: Byte end is 12 bytes in fpc and was 7. fpc gives a packed record the
alignment its own fields keep by their places (UClsPlacedAlign). Files of such
records did not match fpc's. C structs are not affected.
Test: test_packed_records_inside_records.
