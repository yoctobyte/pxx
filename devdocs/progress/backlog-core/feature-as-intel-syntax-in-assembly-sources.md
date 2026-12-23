---
summary: "pxx's assembler reads AT&T syntax only: `.intel_syntax is not supported; this frontend reads AT&T`. llvm's lib/Support/BLAKE3/blake3_{sse2,sse41,avx2,avx512}_x86-64_unix.S are written in Intel syntax (`.intel_syntax noprefix`), so LLVMSupport cannot be built by pxx alone. gcc/gas accept both."
type: feature
track: core
prio: 40
status: open
created: 2026-12-23
found-by: claude-dupwt (llvm ADTTests through pxx)
tags: [assembler, x86-64, llvm]
blocked-by: []
---
# `.intel_syntax noprefix` in .S sources

llvm's BLAKE3 hash ships four x86-64 assembly files in Intel syntax. gas
reads them; pxx's assembler stops at the directive. A build that configures
llvm with LLVM_DISABLE_ASSEMBLY_FILES=ON uses BLAKE3's portable C instead,
but that is the build's choice, not a pxx answer.

Needed: an Intel-syntax reader for the x86-64 assembler (operand order,
`qword ptr [rsp + 8*rax]` memory operands, no `%`/`$` prefixes with
`noprefix`), covering at least the SSE/AVX/AVX-512 instructions those four
files use.
