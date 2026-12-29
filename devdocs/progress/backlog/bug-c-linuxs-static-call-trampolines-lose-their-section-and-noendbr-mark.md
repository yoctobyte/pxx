# bug: Linux's static call trampolines lose their section and NOENDBR mark

Found 2026-12-29 on the all-pxx disk kernel with -fcf-protection=branch and
direct static calls (bug-c-a-call-through-a-functions-own-address-is-indirect,
done): objtool still warns 40 times on vmlinux.o,

    vmlinux.o: warning: objtool: x86_pmu_static_call_update+0x22: relocation to !ENDBR: __SCT__x86_pmu_handle_irq+0x0

for code and data that take a trampoline's address (static_call_update).
objtool accepts that only when the trampoline's instruction is ANNOTATE_NOENDBR.

Linux's ARCH_DEFINE_STATIC_CALL_TRAMP is a top-level asm:

    .pushsection .static_call.text, "ax"
    .align 4
    .globl __SCT__name
    __SCT__name:
    911: .pushsection .discard.annotate_insn,"M",@progbits,8
         .long 911b - . ; .long ANNOTYPE_NOENDBR ; .popsection
    .byte 0xe9 ; .long func - (. + 4)     (or ret / the ret0 form)
    .byte 0x0f, 0xb9, 0xcc
    .type __SCT__name, @function ; .size ...
    .popsection

gcc's core.o has .static_call.text (0xe0 bytes) and .discard.annotate_insn
with 28 entries pointing into it. pxx's core.o has neither: each
__SCT__ is an 8-byte FUNC in its own `.text` section, as CFsaResolveCalls
(slot 5) makes it, and the annotation entry is gone.

What it costs: objtool's 40 warnings; on an IBT CPU nothing (a trampoline is
only ever called directly, now that static_call sites are direct calls). The
trampolines sit in .text instead of .static_call.text, which the kernel's
linker script places in .text anyway (STATIC_CALL_TEXT).

Wanted: the trampoline in .static_call.text and its annotate_insn entry kept,
as gas would assemble the asm. Test: objdump/readelf of an object with one
DEFINE_STATIC_CALL-like asm shows both sections and the relocation.
