---
prio: 30
type: bug
status: backlog
---
# xtensa: a managed field at an odd address in a packed record faults

`packed record b: Byte; s: string end`: assigning, reading or releasing `s`
faults on xtensa, and so do a dynamic array field and passing `a[2].i` of such a
record to a `var` parameter. The generated code reads other fields bytewise
(bug-a-a-packed-record-at-an-odd-address-faults-on-xtensa), but the runtime
helpers (PXXStrAssign, the array helpers, a callee's `var` parameter) get the
address and use word accesses. Either refuse such a field on xtensa, align it,
or go through an aligned temporary. x86-64 and arm32 are fine.

2027-01-01: `test/test_values_at_odd_addresses_in_a_packed_record.pas` shows the rest of it under
qemu: Variants, records of two Int64 passed and returned, records with a string and a Double,
and Doubles through a pointer or a `var` parameter all end in a bus error at an odd address.
