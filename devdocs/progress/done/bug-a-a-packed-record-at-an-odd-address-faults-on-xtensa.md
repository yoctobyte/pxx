---
prio: 65
type: bug
status: done
---
# A packed record at an odd address faults on xtensa

xtensa (ESP32, S3) faults on a word load or store at a misaligned address. A
field of a record with a misaligned field took the byte path, but these did not:

- `packed record i: LongInt; c: Byte end`: its own offsets are fine, but the
  second element of an array of them is at 5, and so is one inside another
  packed record;
- an element of an array field, or a field of an ordinary struct inside a packed
  one, and `+=` / `++` on those (the address was parked in a temporary);
- a packed bit-field read through a window wider than its declared type.

RecHasMisalignedField now looks at the record's own alignment (C: any packed
struct, as gcc; Pascal: when the size puts the next array element off, so that a
packed record over device registers keeps its word accesses) and at the
bit-field's window; IRLowerAddress passes the mark on to elements and subfields,
IRParkedAddr to a parked address. Programs without packed records do not change.

Tests: test/c_packed_struct_fields_at_odd_addresses.c,
test/test_packed_record_fields_at_odd_addresses.pas.
