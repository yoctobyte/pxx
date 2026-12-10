---
title: "C++17: struct X; typedef struct X X; struct X {...} defined a second class (gcc cpp_hashnode has no member ident)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: a class defined after a typedef of its own name

libcpp has `struct cpp_hashnode;` (line-map.h), then
`typedef struct cpp_hashnode cpp_hashnode;` (cpplib.h:34), then the
definition `struct GTY(()) cpp_hashnode { struct ht_identifier ident; ... }`.
`CpParseClassSpec` looked the name up for the definition and found the
typedef, which is not a class, so it declared a new class. Every use
through the typedef stayed incomplete: "`cpp_hashnode` has no member
`ident`" (c-ada-spec.cc, gtype-desc.cc).

A typedef that names a class of the same name now stands for that class
in the class head.

c-family/c-ada-spec.cc compiles.

Test: `test/cpp17/typedef_then_definition_same_class.cpp` in the `--cxx17`
row.
