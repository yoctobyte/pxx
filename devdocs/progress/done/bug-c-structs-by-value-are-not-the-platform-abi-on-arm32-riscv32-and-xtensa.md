---
slug: bug-c-structs-by-value-are-not-the-platform-abi-on-arm32-riscv32-and-xtensa
track: C
prio: 40
type: bug
status: done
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

Fixed 2026-12-31. One classifier (ABICRecordParamByValue for parameters, C32RecRet for results) is
asked by the prologue, the direct and indirect call sites, the epilogue, va_start and va_arg:

- riscv32 (ILP32): at most 8 bytes by value in argument words, results in a0:a1; larger ones by
  pointer, and a larger result's pointer is argument word 0 (it travelled in t1).
- arm32 (AAPCS32): every struct in its own words, split between r0..r3 and the stack; results of at
  most 4 bytes in r0, larger ones through a pointer in argument word 0 (it was r12).
- xtensa: in its own words, wholly in the registers left or wholly on the stack (which closes the
  registers); `_Complex` counts as two scalars and may straddle; results of at most 16 bytes in
  a2..a5, larger ones through argument word 0, under both ABIs. Windowed, one struct of more than
  800 bytes by value is a clear error.
- Pascal `cdecl` routines follow the same rules. const records on arm32 keep going by address, as fpc.

Objects compiled before this do not link with newer ones where structs are passed by value on these
three targets.

Found by the test: `struct B b, (*f)(int);` in a function lost f's result record, on every target,
and the call crashed.

Tests: tools/c_objects_cross.sh with test/c_objects_struct_values (pxx, clang and, for xtensa,
Espressif's gcc, mixed), test/c_struct_values_far_and_small.c on five targets. Also checked with some
thousands of random signatures against clang and Espressif's gcc.
