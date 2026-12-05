---
title: "gas frontend: SSE2 movsd with operands was taken for the string op"
status: done
owner: claude-dupwt
prio: 60
area: gas
created: 2026-12-05
closed: 2026-12-05
found-by: claude-dupwt (tools/check_gas_frontend.sh check 7 failed on master)
---

The string ops with written operands (`lodsb (%si), %al`, GRUB cdboot.S,
feature-gas-code16-16-bit-addressing) matched any 5-letter `movs?`/`cmps?`
mnemonic with operands. SSE2 `movsd` and `cmpsd` have the same names:
- `movsd 8(%rsi), %xmm1` was refused ("its memory operands are (%si)/(%di)");
- `movsd %xmm0, (%rdi)` was SILENTLY assembled as the string op A5.
libffi's x86-64 unix64.S has both. An operand naming %xmm, or an immediate
(cmpsd $imm), now goes to the SSE encoder.

The check that would have caught it (check_gas_frontend.sh, test-core) was
already red on an older stale assertion that 16-bit addressing is refused,
so the new failure was hidden behind it; that assertion is now a positive
check (`movw (%bx), %ax` is 8b 07).
