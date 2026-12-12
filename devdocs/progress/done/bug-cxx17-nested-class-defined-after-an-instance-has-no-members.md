---
title: "C++17: a nested class defined out of its class template after an instance was made had no members (istream >> x)"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-12. CxtCloneMembers gives an instance its own copy of each nested class, cloned from whatever the pattern holds at that moment. <istream> declares `class sentry;` inside basic_istream, then explicit member specializations (`template<> basic_istream<char>& basic_istream<char>::getline (...)`) that instantiate basic_istream<char>, and only then defines `template<...> class basic_istream<_CharT, _Traits>::sentry {...}`. The instance's sentry stayed memberless, and every `is >> x` failed with no constructor of `sentry` takes 2 arguments (ninja's util.cc). The parser now calls CpNestedDefHook (CxtRefreshNestedClones) after a qualified class definition, which clones the bases and members into every existing instance's still-empty copy under that instance's arguments. Test test/cpp17/nested_class_defined_after_an_instance.cpp."
---

Only one level of nesting is refreshed: O<C>::N defined late. O<C>::N::M,
defined late while O<char> exists, would need the walk to recurse.
