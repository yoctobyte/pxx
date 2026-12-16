---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a local constexpr/const used as an explicit function template argument was silently 0
---

MISCOMPILE, no diagnostic: `constexpr int M = 2; f<M> ()` returned 0 and `std::get<N> (tuple)` read element 0. Value arguments of a template-id are resolved where they are written (CxsResolveValueArgs) only for class template-ids; a function template-id's were left to the deduction, which evaluates them where no local is visible, and an unresolved value became 0. Class template-ids (S<M>::v) and namespace-scope constants were right. Present on latest-68443630f8 and before. CxsName now resolves a template-id name's value arguments. Found through llvm Path.cpp is_absolute_gnu, `std::get<Native> (Path)`, where element 0 (a StringRef) was compared to a bool: no viable operator==.

Test: cpp17/local_constant_as_a_function_template_argument_keeps_its_value.
