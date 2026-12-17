---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a value template argument naming an enumerator found through a base class of the enclosing class folded to 0 (llvm PointerSumTypeTest: every is<N> was is<Float>)
---

# A template argument naming a base class's enumerator folded to 0

`a.is<Int1> ()` in a TEST_F body (a class derived from the fixture that
declares `enum Kinds { Float, Int1, Int2 }`): the evaluator's fallback
name lookup (CxeTemplateName) walked the enclosing scopes with CtLookup,
which does not search a class scope's bases. The argument did not fold,
and the instance was made with the value 0: is<Int1> and is<Int2> were
is<Float>. PointerSumTypeTest.Is, Get and Cast failed.

Fix: compiler/cxx_constexpr.inc. CxeLookupWithBases looks the name up from
a scope outwards, and searches a class scope's bases (CxtMemberDecl).
CxeTemplateName falls back to it.

Still true: an unfolded value template argument still becomes 0 in the
instance instead of an error. This fix only removes one way to get there.

Test: test/cpp17/template_argument_names_an_enumerator_of_a_base_class.
The published compiler fails on it.
