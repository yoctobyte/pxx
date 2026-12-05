---
track: A
type: bug
prio: 40
status: done
blocked-by: []
found: 2026-12-05
found-by: claude-pxx
owner: claude-pxx
---

# riscv32: a double or int64 on the stack is not 8-byte aligned

The RISC-V psABI aligns a stack argument to the greater of its type's
alignment and XLEN, so a 2 x XLEN scalar (double, int64) that lands wholly on
the stack starts at an 8-byte aligned slot. pxx packed the argument words, so
once a scalar sat at an odd stack word every later argument was read one word
off. Measured against riscv32-esp-elf-gcc 15.2 (-march=rv32imc -mabi=ilp32):
`int h2(int z, double a, b, c, d, e, int k)` -- d splits a7 and the first
stack word, e starts at stack byte 8 (pxx: 4), k at 16 (pxx: 12). pxx answered
0 where gcc's callee computes 75. Pre-existing on master; found while linking
the riscv32 long double mixed-link test
(bug-c-long-double-is-8-bytes-in-pxx-and-16-in-gcc).

## Fix (2026-12-05, claude-pxx)

- ir_codegen_riscv32: Rv32PadStackPair pushes one zero word before a double or
  int64 whose first word would be an odd stack word (word index >= 9 and odd).
  The direct call's double and int64 arms and EmitCallArgWordsRISCV32 (indirect
  and virtual calls) call it. A scalar split between a7 and the stack is not
  padded, and neither is one in registers (the even-register rule is a
  variadic one, already applied by the variadic arm).
- The callee spills skip the same word: the C arm (cparser.inc) and the shared
  arm (ir_codegen.inc, scalars only; a 5-8 byte record keeps its word).
- va_start's named-word count (cparser.inc) applies the same padding.

Not covered: a 5-8 byte record with 8-byte alignment (`struct { double d; }`)
wholly on the stack keeps pxx's packed word.

Test: c_long_double_mixed_link_rv32 (its `late` row passes seven doubles, then
structs and an int past the registers, behind a long double result pointer).
