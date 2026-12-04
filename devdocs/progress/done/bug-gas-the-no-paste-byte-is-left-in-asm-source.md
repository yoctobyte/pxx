---
title: "gas: the preprocessor's no-paste byte was left in .S source (`jmp *RAX` with `#define RAX %rax`)"
status: done
owner: claude-dupwt
prio: 60
area: asm
created: 2026-12-04
found-by: pxx2's GRUB 2.14 census (lib/i386/relocator{16,32,64}.S)
---

The C preprocessor puts a #2 byte between two characters of adjacent tokens
that could otherwise join (`*` then a macro expanding to `%rax`). The C lexer
reads it as a token break; GasAssemble dropped the paint byte #1 but left #2
in the text, so `jmp *RAX` reached the instruction reader as `*` #2 `%rax`
and failed ("cannot read the expression: %rax"). It is now a space, which is
what gcc -E writes there.

Test: test/gas_grub_relocator_forms.S, row gas_grubrel (.text identical to
gcc -c's).
