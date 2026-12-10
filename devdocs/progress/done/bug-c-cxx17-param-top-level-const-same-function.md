---
title: "C++17: f (const S) declared and f (S) defined were two overloads (gcc prime-paths ambiguous insert)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: top-level cv on parameters is not part of the function type

[dcl.fct]/5: after forming the parameter type list, top-level cv-qualifiers
are deleted. gcc's prime-paths.cc declares
`bool insert (const array_slice<const int>);` in `trie` and defines
`trie::insert (array_slice<const int> path)`. pxx kept both as overloads,
so `insert (array_slice<const int> (path))` was "ambiguous for a call to
`insert`" (2 census rows).

`CpDeclarator` now builds a function type from its parameter types with
top-level cv removed (`CpParamTypesNoTopCv`). The parameter declarations
keep their cv, so `const int x` stays read-only in the body.

prime-paths.cc compiles.

Test: `test/cpp17/param_top_level_const_same_function.cpp` in the `--cxx17`
row.
