---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: using BaseT::BaseT; with BaseT a member alias of the base inherited no constructor
---

CxsInheritedCtors matched `using parent::parent;` against a typedef in the class's own scope. llvm's mapped_iterator_base declares `using BaseT = mapped_iterator_base;` itself, and MappedIteratorTest's local CustomMapIterator says `using BaseT::BaseT;`: no constructor of CustomMapIterator took the vector iterator. The alias is now also looked up in the base.

Test: cpp17/constructors_inherited_through_a_bases_self_alias.
