---
title: "C++17: `FlatTuple::FlatTupleBase(...)` as a constructor template's mem-initializer was not found"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. googletest 1.15 (leveldb's third_party) failed in every test unit with 'expected a member or base to initialize (at FlatTuple)'. The X::Base(...) mem-initializer rule took the class from the constructor's scope, which for a constructor template is its template scope. It now looks one scope up. Test test/cpp17/leveldb_partial_spec_declared_first_tag_beside_function_braced_ctor_fit.cpp."
---
