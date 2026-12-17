---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a class's member typedef naming a namespace typedef of a decltype (doctest's `typedef decltype(sizeof(void*)) size_t;` in std) substituted to the raw decltype, which counts as dependent; std::iterator_traits never matched and json unit-user_defined_input failed with "a dependent name outside a template instantiation"
---

# A member typedef of a namespace decltype typedef stayed dependent

    namespace std { typedef decltype(sizeof(void *)) size_t; }   // doctest.h, before any std header
    struct It { using difference_type = std::size_t; ... };
    std::iterator_traits<It>::iterator_category                  // empty traits: __void_t<...> failed

CxtMemberType (cxx_template.inc) returned the typedef's CtDType, still a
ctkDecltype, and CtIsDependent counts every decltype as dependent, so the
__iterator_traits partial specialization's __void_t argument failed to
substitute. A typedef in concrete scope (CxtConcreteScope: no template
parameters on its chain) with a decltype type is now resolved through
CxtDecltypeOf when it is named as a member. Found by reducing doctest.h
(196 declarations) to that one typedef.

Row: cpp17/a_member_typedef_of_a_namespace_decltype_typedef_is_concrete.
