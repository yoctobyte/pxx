---
summary: "a := x for a by-value string[N] parameter wrote over the pointer in the frame (riscv32, xtensa)"
type: bug
prio: 90
track: A
status: done
---
# A store to a by-value short string parameter crashes on riscv32 and xtensa

The slot holds the address of the caller's copy, as for a `var` parameter; the two back
ends asked `IsRef` only. They now ask `ABIParamSlotHoldsValueAddr`.

In v458 and before. Fixed 2027-01-01. Tests: `test/test_stores_to_short_string_parameters.pas` (compared with fpc).
