---
title: "C++17: member lookup took the first base's hit, ignoring a dominating declaration in a later base"
status: done
owner: claude-dupwt
created: 2026-12-12
area: cxx17-frontend
summary: "CpLookupBases (compiler/cxx_parse.inc) returned the first declaration found depth-first. With virtual F, X : C, B and B declaring P (and using F::P), X's P was F::P, reached through C, instead of B's set, which dominates it. cmake's four export generators (cmExportBuildCMakeConfigGenerator:71, cmExportInstallAndroidMKGenerator:57, cmExportInstallCMakeConfigGenerator:82, cmExportInstallPackageInfoGenerator:87) had no viable PopulateInterfaceProperties. Now, when the hit lies below a base, the later concrete bases are searched too, and a hit in a class derived from the first hit's class wins. All four compile."
---

# Fix

In CpLookupBases' concrete-class base loop, a hit whose declaring class is
not the direct base itself starts a search of the remaining bases. A later
hit d2 replaces d when d's class is a proper base of d2's class
(CpIsBaseClassOf). CpFoundViaSpec follows the decl that is kept.

Only concrete (ctkClass) bases are searched. Specializations still being
looked up through the primary template keep the first-found rule.

# Test

test/cpp17/member_found_through_a_virtual_base_is_hidden_by_a_later_base.cpp:
g++ prints `6 3 200 6`. Writing it found the crash in
bug-cxx17-virtual-base-slot-with-a-virtual-primary-base.
