---
prio: 40
---

# aarch64: what a freestanding kernel needs from the C compiler

- **Type:** feature (C frontend, aarch64 backend and assembler)
- **Status:** backlog
- **Opened:** 2026-12-22
- **From:** the Rainyday kernel's aarch64 port (its tickets 0167, 0168)

Rainyday's `kernel/arch/aarch64` is built with clang and lld only. To build
it with pxx (`--target=aarch64 --emit-obj --freestanding`), as its x86-64
kernel is, these are missing (from what the pxx session said on 2026-12-22;
not tried by the kernel side):

1. Inline and `.S` assembly: `mrs`/`msr` of named system registers and of
   the generic form (`s3_0_c12_c12_0`), `msr daifset/daifclr`, `isb`,
   `dsb`/`dmb` with their options, `tlbi`, `dc`, `ic`, `eret`, `wfi`,
   `yield`, `svc`/`hvc`/`smc`, `brk`, `hlt`, `ldtr`/`sttr` (and `b`),
   `ldxr`/`stlxr`, `ldp`/`stp` of q registers, `adrp` with `:lo12:`, `.inst`.
2. `-mgeneral-regs-only`: no FP or SIMD register in generated code (a
   program's values are in them while the kernel runs).
3. x18: a way to keep it out of use (`-ffixed-x18`). Not needed today.
4. Linking a kernel image: a base address of 0xFFFFFFFF80000000, one
   section placed first (the Image header), symbols for the bss's ends.

## Acceptance

`make -C kernel PROFILE=aarch64` with pxx builds an Image that passes
Rainyday's `tools/arm64test.sh`.
