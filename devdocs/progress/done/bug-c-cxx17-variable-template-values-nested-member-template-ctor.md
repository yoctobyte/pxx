---
title: "C++17: variable template-ids evaluated as false under substitution (silent); nested member template instance taken for a template; value args in redeclaration tests"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: std::optional runs (variable templates, _Optional_payload_base::_Storage)

1. **Variable template-ids as template arguments were false (silent).**
   `S<isi<U>>::v`, `enable_if_t<isi<U>, bool>` and std::__and_v<...> in
   libstdc++'s `_Requires<...>`: under substitution the constant
   evaluator reached the variable template itself, failed, and the
   argument stayed 0. SFINAE therefore silently picked the wrong overload
   (`f (1)` called the floating-point one). Both of optional's `_Up&&`
   constructors survived, giving "ambiguous for a call to optional".
   `CxeName` now specializes the variable template under the substituted
   arguments (defaults filled in, a trailing pack gathered,
   `CxeVarTmplArgs`), instantiates it (which expands a fold over the
   pack) and evaluates the initializer with the arguments bound.
2. **A member class template's instance was taken for a template.**
   `CxsIsTemplated` walked from `base<int>::St<int>` (an instance of a
   member template, scoped in that template's parameter scope) up into
   the parameter scope, so its constructor template's specialization was
   never instantiated. Only a prototype was emitted, and the symbol was
   undefined at load time (`_Optional_payload_base<int>::_Storage<int,
   true>::_Storage<int> (in_place_t, int &&)`). The walk now stops at an
   instantiated class. The pattern chain in CxtInstantiateFunc is also
   followed to any depth.
3. **Value arguments in redeclaration tests.** `CpSameRedeclType` told
   value template arguments apart by nothing, so two `typename
   enable_if<..., bool>::type` types with different conditions compared
   equal. Values are now compared by literal value or by spelling
   (`CpSameExpr`).

e2e optional.cpp now runs and matches g++.

Test: `test/cpp17/variable_template_values_and_nested_member_template_ctor.cpp`
in the `--cxx17` row. Left open:
backlog-cfront/bug-c-cxx17-pack-variable-template-in-nttp-type-merges-overloads.
