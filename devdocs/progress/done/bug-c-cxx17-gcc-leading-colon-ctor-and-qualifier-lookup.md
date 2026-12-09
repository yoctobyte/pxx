---
title: "C++17: ::N::S::S( constructor definitions; a name before :: past a variable"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: two qualified-name quirks from gcc's sources

Reported by pxx2's census of gcc 15.2's host sources: after glibc, every
file stopped at the first, then the second. Test:
`test/cpp17/gcc_qualified_names.cpp` in the `--cxx17` row.

- `inline ::wi::S::S(int a) : v(a) {}` (wide-int.h:724) was "expected a
  declarator". The decl-specifier parser's leading-`::` branch read
  `::wi::S::S` as a type through the injected class name. It now checks
  for an out-of-line constructor first (`CpQualifiedCtorAhead`), as the
  identifier branch already did.
- `wi::neg_p (wi)` inside a function with a parameter `wi`
  (wide-int-print.h:43) was "`wi` is not a namespace or class". A name
  before `::` considers only namespaces, types and templates
  ([basic.lookup.qual]/1). The qualifier lookup now keeps looking outward
  past variables, parameters, fields, functions and enumerators.
