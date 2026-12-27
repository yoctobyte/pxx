---
summary: "Inline asm: [name], `dword ptr name`, jumps to @l, `align`, movntdq, a body without `assembler`"
type: bug
prio: 40
track: P
---

# Inline asm: [name], `dword ptr name`, jumps to @l, `align`, movntdq, a body without `assembler`

**Status: fixed 2026-12-27 (dupwt).** x86-64. Numeric labels (@1, @@1) were skipped without a word. The hermes unit of fpc compiles and runs.
