---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a derived prvalue converted to its base by value called the base's copy constructor
---

CxsConvert slices a derived xvalue through the base's move constructor, but a prvalue took the const Base & path: the copy constructor, also when it is deleted. llvm Expected::takeError's `HasError ? Error (std::move (...)) : Error::success ()` (ErrorSuccess derives from Error, whose copy is deleted) referenced the undefined Error::Error (const Error &) from 36 SupportTests objects. A prvalue is now materialized and bound as Base&&, like an xvalue.

Test: cpp17/conditional_with_a_derived_prvalue_moves_it_into_the_base.
