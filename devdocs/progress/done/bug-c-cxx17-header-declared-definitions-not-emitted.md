---
title: "C++17: definitions in the .cc of functions declared in a header were not emitted (or were static)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: header-declared, main-file-defined functions were dropped

A silent miscompile that made many gcc census "ok" rows hollow. gcc's
rtl-ssa/insns.cc, functions.cc, changes.cc and movement.cc all produced the
same 9030-byte object: none of their code.

1. Sema (CxsAnalyze) took as roots only the functions and variables whose
   declaration token is in the main file. A redeclaration reuses the
   header's decl (CpDeclare), so a function declared in a header and
   defined in the .cc was never analysed or emitted unless the file itself
   called it. The definition's body being in the main file now makes it a
   root too.
2. Emit (CxgDefinedInClass) judged "defined in its class" by token
   distance: a body after the class, within 100000 tokens of the
   declaration, whose parameter scope's parent is the class scope. An
   out-of-line member defined near its class also passes that test, so it
   was emitted `static` and nothing could link to it. A parameter scope
   with CpAltOf set (the parser marks an out-of-line definition so) now
   means "not in class".

With both, insns.cc is 62 KB of code, functions.cc 32 KB and changes.cc
82 KB, and they still compile. The rest of the census needs re-running:
more code is analysed now, so some "ok" rows may turn into real errors.

Test: `test/cpp17/out_of_line_definitions_from_header.cpp` (+ `.h`) in the
`--cxx17` row checks the program runs. The export itself was checked with
nm (`_ZNK3ool4costEv`, `_ZN3ool5twiceEi`, `_Z8ool_freei`, `ool_count`).
