---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a mem-initializer `G::base (p)` naming a template base through the class was "a mem-initializer names a non-class"
---

CpParseFuncBody takes `X::B (...)` as the base of the class whose template B names (googletest's FlatTuple::FlatTupleBase), but only when B looked up as the template. In a class derived from base<G, int *>, `base` looks up first as that instance's injected class name, a class: the case was skipped and `G::base` parsed as a type that names no class (llvm IteratorTest's local InputIterator with `InputIterator::iterator_adaptor_base (It)`). An instance is mapped to its template (CpTemplateOf) too.

Test: cpp17/mem_initializer_names_a_template_base_through_the_class_own_name.
