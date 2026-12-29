# bug: inline asm has no monitorx, mwaitx, serialize, wbnoinvd, vmcall, vmmcall

Found 2026-12-29 building Linux entirely by pxx: arch/x86/lib/delay.c
stopped with "mwaitx not encoded" (delay_halt_mwaitx), and the kernel's
headers use serialize, wbnoinvd and the hypercall instructions in inline
asm too.

## Fixed (2026-12-29)

asmenc.inc encodes them: monitorx 0F 01 FA, mwaitx 0F 01 FB, serialize
0F 01 E8, wbnoinvd F3 0F 09, vmcall 0F 01 C1, vmmcall 0F 01 D9.

Test: c_inline_asm_monitorx_mwaitx_and_serialize (objdump of the object
names all six).
