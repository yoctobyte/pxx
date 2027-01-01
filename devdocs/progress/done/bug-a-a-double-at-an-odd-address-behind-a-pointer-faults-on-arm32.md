---
summary: "A Variant or Double inside a packed record, reached through a pointer or a var parameter, was a bus error on arm32: vldr and vstr need alignment"
type: bug
prio: 70
track: A
status: done
---
# A Double at an odd address behind a pointer faults on arm32

Only a field named through its packed record took the way through the core registers. A
Variant in such a record faulted in every routine that got it, `out` records and hidden
results as well. Floats behind a pointer or a by-reference parameter take that way now
(`Arm32FloatAddrUnknown`); variables, elements of dynamic arrays and fields of objects keep
vldr, and C does. Found by random programs.

In v458 and before. Fixed 2027-01-01. Tests: `test/test_values_at_odd_addresses_in_a_packed_record.pas`,
`test/test_floats_at_odd_addresses_by_reference.pas` (compared with fpc).
