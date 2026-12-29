---
prio: 30
type: bug
status: done
---

# C inline asm: monitorx and mwaitx

Added 2026-12-29 (batch 236). The gas front end had them, the inline assembler
only monitor and mwait; Linux's arch/x86/lib/delay.c uses them.

Test: c_asm_monitorx_mwaitx.
