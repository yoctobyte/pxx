---
slug: bug-c-a-struct-result-between-pxx-objects-on-arm32-and-riscv32
track: C
prio: 60
type: bug
status: done
created: 2026-12-30
summary: "arm32 and riscv32: calling a function in another object that returns a struct stored the result through a stray register."
---

# arm32 and riscv32: a struct result from another object

A function that returns a struct writes it where the caller says, in r12 on arm32 and t1 on
riscv32. For a function in ANOTHER object:

- arm32 loaded the function's address into r12 after the destination, and overwrote it.
  Such a call now goes through lr.
- riscv32 did not pass the destination at all, taking every external function for a
  gcc-built one. It is always passed now; a gcc-built callee ignores t1.
- xtensa passed it only in freestanding objects; now always.

Still open: structs do not travel as the platform's own ABI says on these two targets (or
xtensa), so a call with a struct by value between a pxx and a gcc object is wrong there:
`bug-c-structs-by-value-are-not-the-platform-abi-on-arm32-riscv32-and-xtensa`.

Test: `tools/c_objects_cross.sh` (`test/c_objects_struct_abi_{a,b}.c`).
