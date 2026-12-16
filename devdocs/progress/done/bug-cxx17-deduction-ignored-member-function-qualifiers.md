---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: deducing T (C::*)() const & ignored the member function's cv and ref-qualifiers
---

&E::getInfo (const, no ref-qualifier) matched both T (C::*)() const and T (C::*)() const &, so gmock's testing::Property was ambiguous (llvm unittests/Support/ErrorTest.cpp). CxtDeduceType's function case now requires CtTRefQ and CtTCv to match.

Test: cpp17/member_function_pointer_deduction_matches_cv_and_ref_qualifiers_exactly.
