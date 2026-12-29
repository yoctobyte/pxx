---
summary: "riscv32: a variable index into an array with a low bound past +-2047 read and wrote other memory"
type: bug
prio: 85
track: C
---

# riscv32: a variable index into an array with a low bound past +-2047 read and wrote other memory

**Status: done 2026-12-29 (dupwt).** The low bound was subtracted with one addi, whose 12 bits rv32_addi does not check: `a: array[-4000..10] of Byte` was addressed 4 KB off, over its neighbours, without a word; from about 32K on it crashed. EmitAddImmRISCV32. Constant indices and the other targets were right.
