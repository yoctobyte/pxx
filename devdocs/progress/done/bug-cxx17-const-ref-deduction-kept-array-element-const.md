---
title: "C++17: const T & from a const array deduced T with the element's const"
status: done
owner: claude-dupwt
created: 2026-12-12
area: cxx17-frontend
summary: "Already in the frozen compiler (latest-c058f274b6). CxtDeduceArg matched P's cv off A's top-level cv only, but an array's cv is its element's ([basic.type.qualifier]/3). So `const T &` from \"abc\" deduced T = const char[4], where g++ deduces char[4]. A constraint on the decayed type then failed (cmake's enable_if_pathable<Source>, char * after decay), and overload resolution took a converting overload: silently, a wrong-function bug (Append (const fs::path &) in place of the template), or as an ambiguity (cmCMakePath::Append in cmLocalUnixMakefileGenerator3.cxx:1875). P's cv now comes off the array's element type too, when P is cv T &."
---

Test: test/cpp17/const_ref_parameter_deduces_a_string_literal_without_const.cpp.
g++ prints `40 120 40 50` and `1 0 5 5`. The frozen compiler prints
`41 121 40 50` and `1 0 6 6`.
