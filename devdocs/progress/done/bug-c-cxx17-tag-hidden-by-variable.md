---
title: "C++17: a class or enum name hidden by a same-scope variable was still taken as a type (gcc c-parser enum clause)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: [basic.scope.hiding]/2, a variable hides a tag

gcc c-parser.cc declares `const char *clause = "";`, then
`enum clause { match, adjust_args, append_args } ccode;` in the same block,
then calls `strcmp (clause, "match")`. The name means the variable, since a
variable hides a class or enum of the same name declared in the same scope.
pxx's `CpStartsType` took `clause` as the enum (the newest declaration),
giving "node kind 76 (cnkTypeExpr) not supported".

`CpTagHidden` walks the declaration's CtDShadow chain. A class, union or
enum with a variable, function, parameter, field or enumerator of the same
name in the same scope is not a type for the unqualified lookups in
`CpStartsType`. Elaborated `enum clause` / `struct stat` still reach the tag.

c/c-parser.cc compiles.

Test: `test/cpp17/tag_hidden_by_variable.cpp` in the `--cxx17` row.
