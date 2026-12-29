# bug: an inline-asm `test` of a global stays absolute; `bt` lands a byte off

Found 2026-12-29 booting Linux built entirely by pxx: a triple fault right
after decompression (QEMU: #DF at a low physical address in 64-bit mode).
arch/x86/boot/startup/map_kernel.c runs at its physical address before the
kernel's mapping, and its _static_cpu_has read boot_cpu_data through
`testb $1, %a[cap_byte]` encoded absolute (F6 04 25 disp32,
R_X86_64_32S): a kernel virtual address, unmapped there. gcc writes
`boot_cpu_data+0x72(%rip)`.

The writer turns an absolute operand rip-relative only for opcodes whose
trailing immediate it knows (GlobRefTrailingImm, emit.inc); F6/F7 were left
out "until measured", so they stayed absolute. Worse, `0F BA` (bt with an
imm8) fell under "a 0F opcode carries no immediate", was converted, and its
displacement was one byte short: `btl $3, %a[x]` read the wrong word.

## Fixed (2026-12-29)

GlobRefTrailingImm: F6/F7 by the ModRM reg field (/0 /1 test: 1 or 4
bytes; /2../7 none), 80 and C0/C1 (imm8), D0..D3 (none), 0F BA (imm8).
Behind 0F the one-byte cases do not apply (xadd, SSE).

Also census.py (and so kcc.py): `-fPIC` gets pxx's -fPIE flags, as `-fPIE`
did (arch/x86/boot/startup, the vDSO).

Test: c_inline_asm_test_and_bt_of_a_global_are_rip_relative (testb,
testl, btl, orb, shll on a global's field: the values, and no absolute
relocation in the object; before the fix bt read 0 and 4 relocations were
absolute).
