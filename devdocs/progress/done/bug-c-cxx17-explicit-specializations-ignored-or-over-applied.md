---
title: "C++17: explicit specializations silently ignored (deduced signature, member template) or applied to every instance (H<int>::f)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: explicit specializations that compiled and ran wrong

Found from gcc's is-a.h (`template <> template <> inline bool
is_a_helper <cgraph_node *>::test (symtab_node *p)`), which failed with
"cannot instantiate test: test has no definition" in symtab.cc,
profile.cc, tree-ssa-uncprop.cc, tree-ssa-tail-merge.cc and others.
Reducing it turned up silent miscompiles; all of these compiled without
error:

| source | g++ | pxx before |
|---|---|---|
| `template<> int f(char)` (args deduced from the signature) | 3 | 1 (primary) |
| `template<> int S::g(int)` (member template) | 5 | 4 (primary) |
| `template<> int H<int>::f()` called as H<long>::f() | 1 | 2 (every instance took it) |

Fixes:
- `CxtSpecialize` uses an explicit specialization chained on the
  template (or on the template a member-template clone came from) whose
  function type equals the specialization's (`CxtExplicitSpecOfType`).
  Only the `f<long>` form, with explicit arguments, worked before.
- A specialization declared by a qualified name is chained to the
  member template of the class it names, and inherits `static` from it
  (`CpInheritStatic`). It no longer competes in overload resolution as a
  function of its own.
- A declarator's qualifier with concrete arguments (`H<int>::`) names
  that instance's scope (`CpSpecMemberScope` under `CpDeclQual`), not
  the pattern's.

Test: `test/cpp17/explicit_specialization_deduced_and_member.cpp` in the
`--cxx17` row, which matches g++.
