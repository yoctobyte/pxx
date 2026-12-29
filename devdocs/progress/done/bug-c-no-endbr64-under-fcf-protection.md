# bug: no endbr64 at function entry under -fcf-protection

Found 2026-12-29 in the all-pxx Linux disk kernel (boot 37,
goal-linux-compiled-entirely-by-pxx.md).

gcc under `-fcf-protection=branch` (Linux with CONFIG_X86_KERNEL_IBT, and
distribution userland by default) starts every function whose address may
be taken with `endbr64` (F3 0F 1E FA). pxx accepts the flag and writes no
endbr64. objtool notices on vmlinux.o:

    vmlinux.o: warning: objtool: pci_root_ops+0x18: data relocation to !ENDBR: pci_read+0x0

On a CPU that enforces IBT (Intel Tiger Lake and later, kernel IBT on), an
indirect call or jump to such a function traps (#CP). QEMU without CET
does not enforce it, so the kernel boots there.

Wanted: under -fcf-protection=branch|full, endbr64 (i386: endbr32,
F3 0F 1E FB) first in every non-static function and every static one
whose address is taken; `notrack` on the jump-table jump, or no
jump tables. Test: objdump of a function whose address is stored in a
table shows F3 0F 1E FA at its entry.

## Fixed (2026-12-29)

-fcf-protection=branch|full (and bare -fcf-protection) set CCfBranch: EmitProcPrologue writes endbr64 (i386 endbr32) first, and so does the over-aligned entry stub (CEmitFrameAlignStub). none/return clear it; check is accepted. The Linux census passes the flag through. pxx makes no jump tables, so there is no notrack jump to write; the only indirect jmp is crtl's __pxx_longjmp, which the kernel does not use.

The disk kernel rebuilt so: objtool gives 0 "!ENDBR" warnings (the build before gave a run of them: pci_root_ops, kobj_sysfs_ops, ...), and it boots to PXX-SHELL: done both with GNU as/ld and with pxx's.

Tests: c_cf_protection_marks_every_function_entry (-O2, -O0, i386), c_cf_protection_none_marks_nothing.
