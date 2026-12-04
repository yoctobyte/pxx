---
title: "C inline asm: .code32/.code64 sections (far return into compat mode)"
status: backlog
owner: ""
prio: 20
area: cfront
created: 2026-12-04
found-by: rainyday syscall32test (the last of its 114 user/ sources that pxx cannot build)
---

syscall32test drops to 32-bit compat mode with `pushq $0x23; leaq 1f(%rip),
%rax; pushq %rax; lretq`, runs `.code32` code (movl $20,%eax; syscall;
`movl %eax, result` with an ABSOLUTE address; `pushl $0x33; pushl $2f;
lret`) and comes back with `.code64`. pxx's assembler has no 32-bit mode
inside an x86-64 template: operand-size defaults, no REX, absolute disp32
for a global (rip-relative does not exist there), and a label's absolute
address as an imm32 (a relocation the inline encoder has never made).

The program needs a non-PIE image below 4 GiB, which pxx's static output is.
Low priority: one kernel test of compat-mode syscalls. Named-global operands,
its other need, landed with feature-c-inline-asm-int3-not-and-rainyday-units.
