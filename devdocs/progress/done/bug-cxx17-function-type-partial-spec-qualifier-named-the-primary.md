---
title: "C++17: `X<R (Args...)>::f` defined out of class named the primary template, not the partial specialization"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. googletest 1.15's gmock-spec-builders.h:1790 'R FunctionMocker<R(Args...)>::InvokeWith(ArgumentTuple&& args)' failed with 'expected ; (at {)'. CpTypeFits (CpMatchSpec, a declarator qualifier's arguments against the partial specializations) had no rule for function types or packs. So the qualifier named the primary: the member typedef was unknown, and a member without one stayed undefined (link: undefined _ZN2FMIFiicEE4Inv2Ei). It now matches return, parameters, variadic and ref-qualifier, and a pack's pattern. Test test/cpp17/function_type_partial_spec_out_of_class_member.cpp."
---
