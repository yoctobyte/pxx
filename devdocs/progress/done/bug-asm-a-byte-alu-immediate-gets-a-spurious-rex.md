---
title: "x86 asm: a byte ALU/shift/unary op got an empty REX prefix when its /ext was 4..7"
status: done
owner: claude-dupwt
prio: 70
area: asm
created: 2026-12-04
found-by: GRUB relocator16.S under .code32 (`andb $(~0x03), %al` "needs a REX prefix")
---

AsmPrefixAndREX takes a register field that the byte-size rule reads as a
register: 4..7 at size 1 are spl/bpl/sil/dil and need REX. The immediate
ALU form, the shifts and the unary group passed their opcode EXTENSION
there, so and/sub/xor/cmp with an imm8 (ext 4..7), shl/shr/sar, not/neg/
mul/imul/div/idiv on a byte register came out as `40 80 E0 ib` etc. In 64-bit
code an empty REX is harmless, so nothing failed; under .code32 the 40 byte
is `inc %eax`, and the 32-bit check refused the line. The extension is
ModRM only; those calls pass 0 now, and a real spl..dil operand still gets
its REX (`subb $2, %sil`).

Test: test/gas_grub_relocator_forms.S, row gas_grubrel (byte-identical to
gcc -c).
