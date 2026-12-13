---
title: "C++17: `T x(U(a), {});` is parsed as a function declaration"
status: done
owner: claude-pxx
area: cxx17-frontend
created: 2026-12-13
summary: "FIXED 2026-12-13: CpParenStartsParams now treats a list element starting with `{` like one starting with a literal: no parameter-declaration starts with a braced-init-list, so the parentheses are an initializer. jsoncpp json_reader.cpp:108 `String doc(std::istreambuf_iterator<char>(is), {});`. Then CxtDeduceArg: a braced list is a non-deduced context for any P but initializer_list or an array, so InputIt comes from the first argument."
---

Source: /data/tmp/testtmp/dupwt/repos/cmake/Utilities/cmjsoncpp/src/lib_json/json_reader.cpp
(flags: /tmp scratch jv/args = the system flags plus cmake-gxx/Utilities,
cmjsoncpp/include, cmake-gxx/Source, -DNDEBUG).

Reduce to: `std::string doc(std::istreambuf_iterator<char>(is), {});`
with `std::istream &is`. [dcl.ambig.res]: it is a declaration only if
it can be one; `{}` cannot be a parameter-declaration, so this is an
object definition, direct-initialized from two arguments.

Test: cpp17/direct_init_braced_argument_not_a_declaration.
