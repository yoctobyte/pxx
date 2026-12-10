---
title: "C++17: a member class template of a class template instance took the pattern's (std::set: _Rb_tree_impl lost its _Header_t base)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: std::set runs

`std::_Rb_tree<...>::_Rb_tree_impl<_Key_compare>` derives from
`_Header_t`, the enclosing template's member typedef `typename
_Node_traits::_Header_t`. The instance's `_M_impl` named the pattern's
member template, whose instantiation had no enclosing arguments pushed. The
base therefore stayed `typename nt<...>::_Header_t`, and `_M_impl._M_header`
was "no member" (stl_tree.h:1625).

In `CxtSubstType`, a template-id that names a member template of a
pattern is now mapped to the instance's own (`CxtNestedInstance`). The
mapping is not re-entered: instantiating the enclosing class while mapping
met its members' template-ids again, and `swap (v1, v2)` through ADL never
finished.

e2e set.cpp runs and matches g++ (e2e: same 15).

Left open: with concrete arguments (`impl<kc>` in `tree<V>`), the member
template-id is not counted as dependent, so a reduction still fails.
Counting it as dependent (`CxtDependent` ctkSpecial) broke tuple,
optional and shared_ptr with ambiguities, so that change was reverted.

Test: `test/cpp17/member_template_base_is_enclosing_dependent_typedef.cpp`
in the `--cxx17` row.
