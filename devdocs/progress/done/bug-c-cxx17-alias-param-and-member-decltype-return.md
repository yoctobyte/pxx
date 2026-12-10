---
title: "C++17: alias-template parameter types bind derived objects; a member template's decltype return naming a member, out of line"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: alias-template parameters, and member decltype returns

From gcc's rtl-ssa (late-combine, fwprop, pair-fusion):

1. `next_call_clobbers (insn_call_clobbers_tree &, insn_info *, I)` given an
   `ebb_call_clobbers_info`. `insn_call_clobbers_tree` is
   `default_splay_tree<...>`, an alias template's specialization, so the
   reference target stayed an unresolved template-id and no derived-to-base
   binding was found ("no viable function"). CxoExistingTarget now resolves
   a closed alias-template specialization to the class it names. Also, a
   P with no template parameter in it now deduces trivially
   ([temp.arg.explicit]/6).
2. `template<typename C> auto lookup (C compare) -> decltype (compare (m_root));`
   in a class template (splay-tree-utils), defined out of line:
   - The decltype, evaluated under the instance's arguments, typed `m_root`
     as the pattern's `N`. The unevaluated field reference now substitutes
     a dependent member type under the active context.
   - The out-of-line definition was not matched to the in-class
     declaration (two decltype types are distinct nodes), so its body was
     never instantiated (an undefined symbol at run time).
     CpSameRedeclType now compares decltype operands structurally
     (CpSameExprShape, [temp.over.link]/5).

late-combine.cc and fwprop.cc compile. pair-fusion.cc moves on to
`array_slice {...}` (rtl-ssa member-fns.inl:51).

Test: `test/cpp17/alias_param_and_member_decltype_return.cpp` in the
`--cxx17` row.
