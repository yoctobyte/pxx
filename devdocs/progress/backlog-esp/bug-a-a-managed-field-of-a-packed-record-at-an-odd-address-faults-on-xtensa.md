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
