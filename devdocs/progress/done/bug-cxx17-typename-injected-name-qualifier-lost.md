---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: typename X::m with X the injected class name and m from a dependent base had no qualifier type
---

Inside template <class T> struct VI : base<VI<T>, T *, const T>, `typename VI::reference` names base's member, unknown while parsing: CpParseTypeName made a dependent type of the qualifier's type, but the injected class name gave none (`typename <none>::reference`), and sema could not resolve it. It is now qualified by VI<its parameters> (a partial specialization's own arguments). llvm ImutAVLValueIterator::operator* (ImmutableSetTest: invalid operands to ==).

Test: cpp17/typename_injected_class_name_qualifies_a_member_from_a_dependent_base.
