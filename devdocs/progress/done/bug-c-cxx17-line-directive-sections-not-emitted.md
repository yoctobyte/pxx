---
title: "C++17: definitions after a #line naming another file were not emitted"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: definitions after a #line naming another file were not emitted

A cc1 link dry-run on the census objects showed insn-attrtab.o holding one
global symbol and none of its 65 functions; the other generated insn-*.cc
files lost theirs too. They are mostly `#line N "../../gcc/config/i386/i386.md"`
sections. pxx's preprocessor writes a #line like an include marker (no
flags), so the tokens after it belong to another file index, and the root
rule (declared or defined in file 0) took them for header content. Only
what main-file code called was emitted.

Fix: CxsIsOneDefinition also makes a root of a function or namespace-scope
variable with external linkage that is not inline, constexpr, implicit,
defaulted, a friend, a template's, or defined in its class, in the program's
own files (CxFileLower). A header holding such a definition would be a
duplicate at link time in any compiler, so wherever its tokens come from it
is this file's.

Test: cpp17/line_directive_definitions_emitted (main sits after a #line; the
old compiler said "main function not found").
