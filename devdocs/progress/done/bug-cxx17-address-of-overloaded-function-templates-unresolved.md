---
title: "C++17: `&f<P>` of several function templates was never resolved against the target type"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. googletest 1.15's MatcherBase::GetVTable, '{&MatchAndExplainImpl<P>, ...}' with two SFINAE-split static member templates, reached the C stage as the bare name ('undeclared identifier MatchAndExplainImpl'). Every gmock unit using a matcher failed. Three gaps: (1) CxsUnary deferred '&' of an overload set to the target type only for qualified non-template sets, so unqualified '&f<P>' over templates got no type; it now defers any untyped set, carrying the template arguments, and CxsConvert types a non-member pick as a function pointer. (2) CxsAddrOfOverload and CxtDeduceFromType skipped an instance's member templates (pattern is itself a template). (3) Deducing one from the target left its trailing decltype unevaluated; with every argument written, the specialization's resolved type is now the test. Test test/cpp17/address_of_overloaded_function_templates_to_a_function_pointer.cpp."
---
