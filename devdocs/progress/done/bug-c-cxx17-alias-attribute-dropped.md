---
title: "C++17: __attribute__((alias)) was dropped"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: __attribute__((alias)) was dropped

gcc ggc-page.cc defines the extern "C" ggc_internal_alloc_ and declares
ggc_internal_alloc and ggc_internal_alloc_no_dtor as
`__attribute__((__alias__ ("ggc_internal_alloc_")))`; ggc-common.cc does the
same for the cleared variants. The frontend skipped the attribute, so about
550 references in a cc1 link were undefined.

Fix: CpSkipAttributes leaves an alias("t") target in CpLastAlias (reset
before each declarator, which may consume trailing attributes itself);
CpParseSimpleDecl stores it in the new CtDAliasOf. Sema makes every alias a
root, and CxgNeedProto writes `extern <sig> __attribute__((alias("t")));`,
which pxx's C stage already lowers.

Test: cpp17/function_alias_attribute (the old compiler left the names undefined).
