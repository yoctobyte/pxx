---
slug: bug-cpp17-forwarding-packs-and-class-packs
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: A&&... packs were never viable (make_unique, emplace_back), class-pack members did not expand (std::function _M_invoke)
status: done
---

# Forwarding packs and a class template's pack in member functions

- `A&&... a` was parsed as rref(pack(A)): the declarator wrapped the base type
  in the pack before applying `&&`. Every consumer (deduction, CxiCloneDecl,
  CxtSubstList, the ABI's Dp) expects pack(rref(A)), so no call through a
  forwarding pack was viable. CpDeclarator (agreed with workstream A) now
  wraps the finished declarator type.
- A class instance's arguments are flat (H<int, int, long> for <R, A...>);
  CxtBound now binds a trailing pack parameter to the rest of them as one
  pack, so `static int cnt(A... a)` expands to (int, long), and the mangling
  groups them, `_ZN1HIiJilEE3cntEil` (CxbTmplArgList).
- Pack elements are named `a__pk0` (was `a#0`, not a C identifier).

Row: cpp17/template_packs. Open with workstream A: `static_cast<T&&>(t)` emits
the address of a cast temporary (std::forward segfaults).
