---
title: "C inline asm: paddd/paddq/psubd/psubq, pshufb, palignr, shufps and the SHA-256 extensions"
status: done
owner: claude-dupwt
prio: 55
area: cfront
created: 2026-12-04
found-by: pxx2's GRUB 2.14 x86_64-efi census (libgcrypt sha256-intel-shaext.c)
---

libgcrypt's SHA-NI SHA-256 (which GRUB builds) needs, beyond the moves and
logic pxx had: paddd (66 0F FE), pshufb (66 0F 38 00), palignr (66 0F 3A 0F
ib), shufps (0F C6 ib), sha256msg1/msg2 (0F 38 CC/CD) and sha256rnds2 (0F
38 CB, xmm0 its implicit third operand, which must be written as %xmm0).
paddq/psubd/psubq ride along in the same table.

Checked two ways. Every form (xmm0-15, register and memory sources)
disassembles to the same instruction as gcc's (objdump; only the base
register differs, which is allocation). And the row runs the SSSE3/SSE2
ones against gcc. plexus has no SHA-NI, so the sha256* instructions are
compiled in the row but not executed.

Test: row c_grubasm26 (test/c_inline_asm_longlong_ssse3_sha_indirect_call.c).
