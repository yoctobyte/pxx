---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: __attribute__((weak)) on a C++ variable was dropped: a strong definition in every unit
---

The C++ frontend skipped every GNU attribute except alias and abi_tag, so llvm abi-breaking.h's `__attribute__((weak)) int *VerifyDisableABIBreakingChecks = &DisableABIBreakingChecks;`, which every LLVM unit defines, was a strong definition each time: 329 multiple definitions when SupportTests linked. CpSkipAttributes now notes weak (CpLastWeak, cpsWeak in the specifiers), the variable keeps it (CtDWeak) and CxgGlobalDecl emits it to the C stage, which already makes weak data. Functions are not covered yet.

Checked across two units (the row is one): a header defining two weak variables (attribute before and after the declarator) included by two g++-linked units: no multiple definition, values as g++.

Test: cpp17/weak_variable_definition_is_weak.
