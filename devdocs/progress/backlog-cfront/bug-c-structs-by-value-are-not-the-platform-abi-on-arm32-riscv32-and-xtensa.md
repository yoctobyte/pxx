---
slug: bug-c-structs-by-value-are-not-the-platform-abi-on-arm32-riscv32-and-xtensa
track: C
prio: 40
type: bug
status: backlog
created: 2026-12-30
summary: "On arm32, riscv32 and xtensa a named struct parameter or a struct result does not follow the platform ABI; only pxx objects agree with each other."
---

# Structs by value do not follow the platform ABI on arm32, riscv32 and xtensa

x86-64, i386 and aarch64 pass and return structs as gcc and clang do. On the other three a
named struct parameter is a pointer to a copy, and a struct result goes through a private
register (r12, t1, a8). Structs in a variadic tail do follow the ABI on arm32 and riscv32.

So a call with a struct by value between a pxx object and a gcc or clang object is wrong on
these targets, with no message. On ESP this is a C component calling an IDF function that
takes or returns a struct by value.

How to measure: random signatures, pxx and clang objects mixed, linked with ld.lld and run
under qemu. On arm32 (softfp) nearly every signature with a struct differs; signatures
without one agree.

The aarch64 change is the model: one classifier asked by the caller, the prologue and the
epilogue.
