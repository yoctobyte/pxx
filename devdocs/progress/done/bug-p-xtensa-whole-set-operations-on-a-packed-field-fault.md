---
slug: bug-p-xtensa-whole-set-operations-on-a-packed-field-fault
track: P
prio: 45
type: bug
status: done
created: 2027-01-01
summary: "xtensa: assigning, combining or comparing a whole set that is a packed record's field at an odd address faulted (Bus error; LoadStoreAlignment on a chip)."
---

# xtensa: whole-set operations on a set field at an odd address faulted

`packed record a: Byte; s: set of Byte end`: `r.s := [5]`, `r.s + x`, `r.s = x` and passing `r.s` by
value read and wrote whole words. `in`, Include and Exclude were right. They go byte by byte now
when the field may lie at an odd address, as the other fields already did.

Also in the published compiler. Found by random record-passing programs.
Test: test_packed_record_set_fields, both ABIs.
