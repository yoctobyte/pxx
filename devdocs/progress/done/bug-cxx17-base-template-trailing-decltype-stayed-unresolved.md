---
slug: bug-cxx17-base-template-trailing-decltype-stayed-unresolved
title: "A base class template's trailing decltype over its own parameters stayed unresolved and became int"
track: C++
prio: 99
type: bug
status: done
created: 2026-12-11
found-by: claude-dupwt
owner: claude-dupwt
blocked-by: []
summary: "FIXED 2026-12-11. When a class template was instantiated as the base of another template's instance, CxiType's decltype branch for CxiBaseScope >= 0 resolved the expression from the derived class's scope, not from where it was written, so the member function's own parameters were not visible. `static auto child (node_type node, unsigned index) -> decltype (node->m_children[index]) &` (gcc splay-tree-utils.h, reached via default_splay_tree_accessors_with_parent) stayed a dependent decltype and was emitted as int: child() returned the address of a local int. Every child link of rtl-ssa's clobber splay trees was garbage, and pxx-built cc1 segfaulted in late_combine and fwprop2 at -O2 (clobber_info::update_group on null), the most common -O2 failure in pxx2's bulk run. Found by swapping g++'s rtl-ssa objects into the link (accesses.o alone fixed it), then a harness on splay-tree-utils.h. Now that branch looks names up from CpDecltypeScopeOf, as the class-member branch below it already did. Test test/cpp17/base_template_trailing_decltype_over_params.cpp (g++ and new: 2 2, old: -1 -1)."
---
