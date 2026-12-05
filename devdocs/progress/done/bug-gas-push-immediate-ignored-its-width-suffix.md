---
title: "gas: push $imm ignored its w/l width suffix"
status: done
owner: claude-dupwt
prio: 60
area: asm
created: 2026-12-05
found-by: claude-dupwt, comparing Rainyday boot.S with gas
---

`pushw $5` was encoded as the mode's default-width push in every mode: 4
bytes pushed in .code32 (8 in .code64) where 2 were asked for, and in
.code16 `68 05 00 00 00` -- a 2-byte push followed by two stray bytes that
execute as an instruction. Wrong stack layout or wrong code, silently.

Now encoded from the suffix and the mode: pushw 2 bytes (0x66 outside
.code16), pushl 4 (0x66 in .code16, refused in 64-bit), push the mode
default, pushq 8 (a symbolic one keeps the encoder path for
R_X86_64_32S); 6A ib when a constant fits a byte, as gas.

Same batch, size only: .code32 absolute addresses take gas's disp32
(mod=00 rm=101) and moffs (A0-A3) forms instead of SIB no-base
(bug-gas-code32-absolute-addresses-take-the-long-form). Rainyday's
trampoline.S/boot.S now match gas in size; the remaining byte differences
are alignment nops and a same-section global resolved without a reloc.

Test: row gas_c16addr (push cases in all three modes, code32 absolutes),
byte- and relocation-identical to gcc -c.
