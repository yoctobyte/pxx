---
title: "C++17: a call through a member function pointer declared an alias-typed class parameter as int"
status: done
owner: claude-dupwt
created: 2026-12-12
area: cxx17-frontend
summary: "Already present in the frozen compiler (latest-62cdb9b2d2). For `(o.*pmf) (sv)` with a std::string_view parameter, CxgMfpSig cast pmf.p to `int (*)(struct X *, int /* std::basic_string_view<...> */)`: the parameter's type was the alias's unresolved specialization. The callee read a garbage view (its size printed as -238818088). CxgMfpSig now resolves the function type first (CxsResolveT)."
---

# Test

test/cpp17/call_through_member_function_pointer_passes_a_class_alias_parameter.cpp
calls through both a plain and a converted pointer. g++ prints
`size 2` twice and `1 1 6`.
