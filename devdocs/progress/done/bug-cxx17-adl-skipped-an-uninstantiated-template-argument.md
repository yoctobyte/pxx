---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: ADL took a template argument's type as written; a template-id not yet instantiated (std::string's basic_string<char>) brought no namespace, so swap(it1, it2) on json iterators found no std::swap
---

# ADL skipped an uninstantiated template argument

[basic.lookup.argdep]/2.2 adds the associated namespaces of a
specialization's template arguments. CxsAdlCands's AddTypeNs took each
argument's type as stored. When that was a template-id still unresolved
(ctkSpecial `basic_string<char>` behind std::string, not instantiated),
CxsClassOf gave -1 and the argument brought no namespace.
`swap (it1, it2)` on two `nlohmann::detail::iter_impl<basic_json<...>>`
found no std::swap: "`swap` was not declared" (json unit-concepts).

Fix: compiler/cxx_sema.inc AddTypeNs resolves a ctkSpecial or
ctkDependent type (CxsResolveTQuiet) before taking its class.

Not done: a template template argument's namespace (`it<tt<std::map>>`
should bring std through std::map). Rare, and AddClassNs would prepare
the template pattern as a class.

Test: test/cpp17/adl_reaches_the_namespace_of_an_uninstantiated_template_argument.
