---
title: "C++17: __reference_converts_from_temporary and friends were not evaluated"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. libstdc++ 15's __is_invocable_impl::_S_test defaults bool _Dangle = __reference_converts_from_temporary(_Tp, _Res_t). pxx parsed the trait but CxrTrait had no arm for it, so every _S_test (int) failed and std::is_invocable_r was false. cxx_traits.inc now evaluates __reference_binds_to_temporary, __reference_constructs_from_temporary and __reference_converts_from_temporary: true when T is a reference bound from a prvalue U, or from a U that is not reference-compatible and converts. Test test/cpp17/reference_converts_from_temporary_trait.cpp."
---
