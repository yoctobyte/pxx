---
summary: riscv32 and xtensa ignored cdecl on a Pascal routine, so a record result through a cdecl pointer was lost
type: bug
prio: 80
track: P
status: done
---
Since 0131bb835e a struct result follows C on the 32-bit targets: its address is
the first argument. A `cdecl` procedural type said so, but `cdecl` on a routine
was recorded on x86-64, aarch64, arm32 and i386 only, so on riscv32 the routine
still took the address in a register of pxx's own. `r := f(5)` gave zeros and a
result of one word crashed. v458 has the fault.

riscv32 and xtensa record it too now. `@F` of a routine without `cdecl` is still
accepted for a cdecl type there when no record is passed or returned: all else
goes the same way in both conventions.

Row: test_cdecl_fnptr_aggregate_result, now on xtensa as well.
