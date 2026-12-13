---
title: "C++17: `T x(U(a), {});` is parsed as a function declaration"
status: open
owner: claude-pxx
area: cxx17-frontend
created: 2026-12-13
summary: "jsoncpp json_reader.cpp:108 `String doc(std::istreambuf_iterator<char>(is), {});` fails with `expected a parameter type (at {)`: the declaration/expression disambiguation commits to a function declarator (`U(a)` reads as a parameter) and does not back off at a braced-init-list argument, which no parameter-declaration can be."
---

Source: /data/tmp/testtmp/dupwt/repos/cmake/Utilities/cmjsoncpp/src/lib_json/json_reader.cpp
(flags: /tmp scratch jv/args = the system flags plus cmake-gxx/Utilities,
cmjsoncpp/include, cmake-gxx/Source, -DNDEBUG).

Reduce to: `std::string doc(std::istreambuf_iterator<char>(is), {});`
with `std::istream &is`. [dcl.ambig.res]: it is a declaration only if
it can be one; `{}` cannot be a parameter-declaration, so this is an
object definition, direct-initialized from two arguments.
