# bug: a `#` line that is no directive is refused in a .S file

Found 2026-12-29 building Linux entirely by pxx: verify_cpu.S has comment
lines such as `# only ...`, and pxx's preprocessor refused them as invalid
directives. In a .S file (gcc's assembler-with-cpp) such a line is the
assembler's comment: gcc passes it on, gas skips it.

## Fixed (2026-12-29)

cpreproc.inc: in an asm source (CPAsmSource) an unknown directive line is
dropped. Also `pxx --dump-pp x.S` now prints the preprocessed text and
makes no object (the linker scripts: vmlinux.lds.S comes out as gcc -E -P
gives it, one ASSERT joined onto one line).

Tests: gas_hash_lines_that_are_no_directive_are_comments, and its
--dump-pp row.
