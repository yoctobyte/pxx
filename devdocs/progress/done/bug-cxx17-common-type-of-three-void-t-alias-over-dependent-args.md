---
title: "C++17: std::common_type of three types (void_t in partial ordering)"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-12. An alias template's specialization with dependent arguments stayed unexpanded, even when the alias's pattern names none of its parameters (void_t<...> = void). Partial ordering of libstdc++'s __common_type_fold<C, __common_type_pack<R...>, __void_t<typename C::type>> against <C, R, void> then found neither more specialized: common_type<int, long, long>::type was not declared, common_type_t<char, short, long> was int, and chrono's duration_cast between periods failed (common_type<rep, Rep, intmax_t>; ninja's metrics.cc). While partial ordering substitutes synthesized arguments (CxtOrdering, raised in CxtSpecAtLeast0), CxtSubstType now gives such an alias its pattern, even where its arguments do not substitute. Elsewhere the alias stays, so a partial specialization's void_t<...> still SFINAEs. A first version collapsed it whenever the arguments were dependent; that made is_alloc<A, void_t<typename A::value_type, ...>> match everything (cpp17/template_decltype_members caught it). Test test/cpp17/common_type_of_three_and_void_t_partial_ordering.cpp."
---

Found replaying ninja 1.12.1 through pxx (metrics.cc, std::chrono).

Separate and still open: `std::chrono::milliseconds (std::chrono::seconds
(3))`, chrono's converting constructor, sends the compiler into unbounded
recursion (a segfault at the default stack). It does the same with frozen
latest. Ticket: bug-cxx17-chrono-duration-converting-constructor-recurses.
