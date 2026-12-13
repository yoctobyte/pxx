---
title: "C++17: a member template's default template argument naming class members never failed substitution"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. CxtDedFinish0 deferred every member template's default that names the class's members, so `typename = decltype (conv<T> (get ()))` never removed a candidate: libstdc++'s __is_invocable_impl::_S_test accepted any conversion and std::is_invocable_r was true for any callable. Now, under a concrete class (a plain class, an instance with its arguments pushed, or a pattern whose parameters are bound concretely, found through the new CxtBoundInstance, which also covers partial specializations' instances), the default is substituted and a failure removes the candidate. During that probe CxsName resolves an unqualified member of such a pattern to the instance's member, whose types are known; the pattern's get () returned the dependent typename R::type. Test test/cpp17/member_template_default_fails_substitution_under_its_class.cpp."
---
