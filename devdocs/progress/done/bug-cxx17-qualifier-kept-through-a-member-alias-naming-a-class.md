---
title: "C++17: S<int>::type::value looked value up in S<int> when type names a class"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. CpParseQualifier kept the template-id S<int> as the dependent qualifier type after a member typedef that names a class outright (type = std::true_type, already integral_constant<bool, true>), and sema then looked value up in S<int>'s instance: not declared, for any template with a defaulted parameter (libstdc++'s __is_invocable_impl<R, Ret, false, __void_t<...>>::type::value). The qualifier type is now dropped after such a typedef. Test test/cpp17/qualifier_through_a_member_alias_naming_a_class.cpp."
---
