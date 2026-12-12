---
title: "C++17: a base initialised from a derived object (`D (D &&t) : B (t)`) found no constructor when B declares its own"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-12. CxsConstructNode took the implicit copy constructor only for an argument of exactly the class. With user constructors present, a derived-class argument went to those alone: no viable function for a call to `B`. libstdc++'s _Hashtable move constructor initialises `__hashtable_base (__ht)` from the derived table, so moving any std::unordered_map failed (ninja's missing_deps.cc). A derived argument now takes the implicit copy (or move) constructor when no user constructor is viable for it. Test test/cpp17/base_copied_from_a_derived_object.cpp."
---
