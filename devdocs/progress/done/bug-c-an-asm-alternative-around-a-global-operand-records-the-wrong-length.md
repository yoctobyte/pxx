# bug: an inline asm alternative around a global "m" operand records the wrong length

Silent, x86-64, inline asm (AT&T) with a global memory operand: on master
(v458 too) `sym(%rip)` written in the template; on linux-defconfig also an
"m" operand naming a global.

The encoder buffered a global operand in the absolute form, ModRM rm=100 +
SIB 25 + disp32, and AsmBlitBuffered made it rip-relative (rm=101, no SIB)
when the bytes went into the code: one byte shorter. Branches inside the
template were re-resolved from the final layout
(bug-c-an-asm-label-past-a-rip-relative-global-lands-one-byte-late), but
constants the template had already evaluated were not: `.skip` padding, and
label differences written into another section.

Linux's paravirt call is exactly that: `call *%[paravirt_opptr]` with
"m"(pv_ops.op), padded with
`.skip -(((6651f-6641f)-(662b-661b)) > 0) * (...)` and its lengths stored in
.altinstructions. The table said 7 for the 6-byte `ff 15 rel32`, the padding
was missing, and objtool on the defconfig vmlinux.o (orc_create, the
alt_group CFI array indexed by the replacement's offsets) ran past the
array and segfaulted, so no vmlinux was linked. A kernel built anyway would
have patched one byte too many at boot.

## Done, 2027-01-02

- EncModRMAbs writes rm=101 straight into the asm buffer while an x86-64
  AT&T template is encoded (EncAsmRipForm), so the template measures the real
  length. In .code32 that form is the absolute [disp32], and it stays
  absolute (Abs32).
- AsmGlobFixRip marks those fixups; AsmBlitBuffered passes the bytes after
  the displacement (from the instruction's recorded end) as GlobRefRipTrail,
  and EmitGlobRef records the PC32 without rewriting. A rip-form operand with
  no recorded end is an internal error, not an absolute relocation.
- AttEncodeTemplate records every statement's span for its global fixups,
  so a path that does not end in AttNoteRipFix has one too.

test/c_inline_asm_alternative_around_a_global_operand_measures_its_bytes.c
(the table, the padding bytes and the load; answers are gcc's; v458 gives
7 and one padding byte short).
