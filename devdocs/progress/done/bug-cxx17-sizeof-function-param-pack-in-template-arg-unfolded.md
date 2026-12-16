---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: sizeof...(ap) of a function parameter pack was not folded in a template argument
---

The constant evaluator's sizeof... looked up template parameter packs alone (CxtPackLenNamed). In an instantiated body, `std::integral_constant<size_t, sizeof...(ap)>::value` with ap a function parameter pack stayed unfolded: an instance keyed by the expression whose `value` C never declared, and `std::make_index_sequence<sizeof...(ap) - 1>` deduced no index_sequence (llvm STLExtras' all_of_zip, "no viable function for a call to all_of_zip_predicate_last"). CxtPackLenNamed now falls back to the body's function parameter packs (CxiPackOf).

Test: cpp17/sizeof_of_a_function_parameter_pack_folds_in_a_template_argument.
