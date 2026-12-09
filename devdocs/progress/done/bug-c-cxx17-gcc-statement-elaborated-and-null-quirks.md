---
title: "C++17: ::T statements, elaborated tags in parameters and beside variables, __null"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: four parser quirks from gcc's sources

Reported by pxx2's full compile of gcc 15.2's 639 host files, with file
counts. Test: `test/cpp17/gcc_parse_quirks.cpp` in the `--cxx17` row.

- **55 files** (text-art/types.h:176): `::size_t idx = get_idx (coord);`
  was "expected `(`". `CpParseStatement` tried a declaration only for a
  statement starting with an identifier, so a leading `::` always parsed
  as an expression. A `::`-qualified type now declares. `CpStartsType`
  already handled the leading `::`.
- **40 files** (tree-ssa-loop-manip.h:49, lto-streamer.h:342):
  `extern bool f(int u, class T1 *n); extern void g(T1 *);`. A new class
  named by an elaborated specifier was declared in the parameter scope,
  so `T1` was unknown afterwards. Following [dcl.type.elab], it is now
  declared in the enclosing namespace or block, skipping parameter and
  template scopes as well as class scopes. The same root caused a census
  segfault (langhooks.h:178): `struct fixed_point_info` was first named
  in a member function pointer's parameters, landed in a scope with no
  owner, and the mangler crashed on it (`CxbDeclName(-1)`).
- **29 files**: GNU `__null` (NULL in C++) was not declared. It is now
  an integer literal 0 of type `long`, as g++ gives it on LP64, so it is
  a null pointer constant.
- **5 files** (machmode.h GET_MODE_CLASS): with `enum mode_class` and a
  variable `mode_class`, `(enum mode_class) mode_class[m]` gave "node
  kind 76". The elaborated `enum mode_class` found the variable,
  discarded it and declared a new enum in the block scope, which then
  hid the variable. Elaborated lookup now skips the variables and
  functions that hide a tag ([basic.lookup.elab]). That applies to
  enums and also to classes (`struct stat` beside `stat()`).
