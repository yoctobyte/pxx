---
title: "C++17: `Paths::const_iterator i = ...;` through a member typedef of an instance did not declare"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-12. A member typedef of a concrete instance whose type names the template's parameter (ninja's `typedef ExternalStringHashMap<Node*>::Type Paths;`, Type = std::unordered_map<StringPiece, V>) makes the qualifier dependent while parsing. CpStartsType took a dependent name without `typename` for a value, so `Paths::const_iterator i = paths_.find (p);` failed with expected `;` (ninja's state.cc, build.cc, build_log.cc, clean.cc). A dependent qualified name directly followed by an identifier (not an alternative operator token) now starts a declaration: no expression has two names in a row. Test test/cpp17/member_typedef_of_instance_iterator_declares.cpp."
---

Found replaying ninja 1.12.1 through pxx. A typedef of the
std::unordered_map itself (`typedef std::unordered_map<int, int> Q;`) was
fine; only the route through EH<V>::Type was dependent.

The rule also accepts `T::x y;` in a template without `typename`. g++
rejects that, but taking it as a declaration is the only reading that
parses.
