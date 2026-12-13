---
title: "C++17: a constructor `C (...)` was not a converting constructor"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. googletest 1.15's ElemFromList picks FlatTuple's Nth element type with 'Apply(Ignore<0 * I>..., R (*)(), ...)', Ignore having only 'Ignore(...)'. CxoUserConv offered constructors with at least one parameter only, so for N > 0 the Nth type stayed dependent. leveldb's table_test (Values(kSnappyCompression, kZstdCompression) for a TestWithParam<std::tuple<CompressionType>>) failed with 'no viable function for a call to tuple'. An ellipsis-only constructor is now offered with an ellipsis first conversion, which ranks below any standard one (Both(int) still wins for an int). Test test/cpp17/ellipsis_constructor_converts_elem_from_list.cpp."
---
