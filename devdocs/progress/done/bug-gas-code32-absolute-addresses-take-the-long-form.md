---
title: "gas: .code32 absolute addresses took the long SIB form"
status: done
owner: claude-dupwt
prio: 30
area: asm
created: 2026-12-05
found-by: claude-dupwt (Rainyday trampoline.S vs gas)
---

See bug-gas-push-immediate-ignored-its-width-suffix: GasCode32Abs rewrites
the SIB no-base absolute (7 bytes for movl x,%eax) to disp32 or moffs (5),
as gas. Row gas_c16addr.
