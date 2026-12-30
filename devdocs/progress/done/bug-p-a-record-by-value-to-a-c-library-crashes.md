---
slug: bug-p-a-record-by-value-to-a-c-library-crashes
track: P
prio: 60
type: bug
status: done
created: 2026-12-30
summary: "A Pascal external or cdecl routine, or a cdecl callback, with a record parameter by value passed pxx's own form (a pointer, or a value where the code expected an address) and crashed; record results from C crashed on x86-64."
---

# A record passed by value to or from C

`function DrawIt(p: TVector2; c: TColor): LongInt; cdecl; external 'x'` crashed, as did a
record result and a callback taking a record. The C front end already classified records for
each target; Pascal never asked. An external routine, a cdecl routine and a cdecl procedural
type now pass and take records as C does on x86-64, i386 and aarch64.

On arm32, riscv32 and xtensa records keep pxx's own form (see
`bug-c-structs-by-value-are-not-the-platform-abi-on-arm32-riscv32-and-xtensa`); on arm32 a
record of 5 to 8 bytes lost its second word in a cdecl call and goes by address now.
Records with managed fields keep going by address, and so do `const` records, where fpc
passes them by value (`bug-p-cdecl-methods-and-const-records-are-not-c`).

Checked with 1,900 random signatures against a gcc library, both directions, x86-64 and i386.

Tests: `test/test_records_by_value_to_c.pas`, `test/test_cdecl_record_parameters.pas`.
