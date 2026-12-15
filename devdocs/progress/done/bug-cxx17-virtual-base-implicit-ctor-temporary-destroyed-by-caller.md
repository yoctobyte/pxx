---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: the implicit base-object constructor of a class with virtual bases left its member initializers' temporaries for the caller to destroy
---

`struct B : virtual V { std::string d = "bdir"; };` used as a base of an
implicit-constructor class `C : A, B`: cximpl_ctor2_cx1B declared the
allocator temporary t0, but its `_ZNSaIcED1Ev(&t0)` landed at the end of
cximpl_ctor_cx1C, an undeclared name (pxx2's cmake vcall_diamond repro).
With a user-declared `C() {}` it compiled but the temporary was never
destroyed.

CxgImplCtor2 now does what CxgImplCtor already did: the full-expression
temporaries its prologue queued are destroyed at the end of the function
that declares them.

Test: cpp17/implicit_base_constructor_of_a_class_with_virtual_bases_destroys_its_member_initializer_temporaries.
