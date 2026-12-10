---
title: "C++17: a braced default argument (attr_state = {}) had no target type; ADL for calls missed the namespace enclosing an inline namespace"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: `T p = {}` default arguments; inline namespaces in ADL

1. gcc c-parser.cc declares
   `c_parser_statement_after_labels (..., attr_state = {})`. `CxsDefaults`
   analysed the default `{}` with no target type, which gave "no
   constructor of `attr_state` takes <none>" at every call that used the
   default. A braced default now initializes the parameter's type
   (`CxsInitListTo`), once, and is shared by every call. c-parser.cc moves
   on to line 7314 (`tok = {}`, ambiguous operator=, handed to the operator
   lane).

2. ADL for calls (`CxsAdlCands`) looked only in the innermost namespace of
   an argument's class. [namespace.def]/7 adds the namespace enclosing an
   inline namespace, at every level, so
   `std::__cxx11::basic_string` finds functions declared in `std`. pxx did
   the same for operators in `CxsOperatorCands`.

Tests: `test/cpp17/braced_default_argument.cpp` (new) and
`test/cpp17/argument_dependent_lookup_for_calls.cpp` (extended) in the
`--cxx17` row.
