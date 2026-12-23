---
prio: 70
---
# bug: C stack arguments aligned above 16, and structs before a variadic tail

- **Type:** bug, silent wrong values. **Opened and fixed:** 2026-12-23.

Found while checking 32-byte vectors by value between pxx and gcc objects.

1. x86-64: an argument in memory whose type is aligned to more than 16 (a
   32-byte vector, `struct __attribute__ ((aligned (64)))`) was put at a
   multiple of 16. gcc puts it at a multiple of its alignment, so either side
   read the wrong bytes when another stack argument came first. gcc's va_arg
   aligns the address itself, so the caller now also aligns rsp for such a
   call (ir_codegen.inc SysVMemArgAlign, callAl).
2. A variadic function with a named struct, `f (struct big b, int n, ...)`:
   va_start counted every parameter that is no float as one integer register
   and no stack, so va_arg read the struct's own bytes. This needed no gcc
   object and no vector. x86-64, aarch64 and i386 (X64NamedArgsLayout,
   ABIA64NamedRegs, ABIA64NamedStackBytes); arm32 and riscv32 were right.

Rows: c_stack_args (pxx and gcc objects in every combination), and the one-file
program on i386 and aarch64. The published compiler fails them.

Not checked: aarch64 against gcc objects, and wasm32 and xtensa.
