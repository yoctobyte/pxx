---
title: "C++17: a dependent name with a leading :: was read as a type"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. googletest 1.15's GMOCK_KIND_OF_ is 'static_cast<TypeKind>(::testing::internal::KindOf<type>::value)'. CpStartsType's leading-:: branch called every dependent qualified name a type, so the operand read as a functional cast and failed with 'expected ( (at ))'. Every leveldb gmock-using unit failed. The unqualified branch already required a following name (T::type x); the :: branch now does the same. Test test/cpp17/global_qualified_dependent_value_and_functional_cast_member_call.cpp."
---
