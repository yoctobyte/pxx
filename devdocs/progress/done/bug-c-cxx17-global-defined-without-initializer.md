---
title: "C++17: a variable defined without an initializer was not emitted"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: `FILE *asm_out_file;` was not emitted

The cc1 link dry-run had asm_out_file (toplev.cc), alias_pairs (varasm.cc),
all_translation_units (tree.cc) and more undefined. Each is declared
`extern` in a header and defined in its .cc without an initializer.
Two causes:

- A redeclaration merges into the first declaration and keeps its
  cdfExtern. CtDBody stays empty, so CxgGlobal emitted `extern T x;` and
  nothing defined it. When the file used the variable, the old compiler
  stopped with "declared extern and used, and nothing defines it".
- Roots needed a body, so a variable defined without an initializer and
  not used in its own file was never emitted at all.

Fix: CpParseSimpleDecl marks a namespace-scope (or out-of-line member)
variable declared without `extern` as cdfDefined and clears cdfExtern.
CxsAnalyze makes a non-static, defined variable in a program file a root.

Test: cpp17/global_defined_without_initializer (fails on the old compiler).
